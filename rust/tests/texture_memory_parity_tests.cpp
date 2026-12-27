// Compares the memory of the pictures, and what they are read from, in Rust with the C++ code it replaced
// (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldTextureMemory.h"

#include "es_rust.h"

#include <cstdio>
#include <iterator>
#include <random>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	EsText view(const std::string& text)
	{
		return { reinterpret_cast<const uint8_t*>(text.data()), text.size() };
	}

	std::string path()
	{
		static const char* PARTS[] = { "a", "B", "_", "__", "game", "/", ".", ",", "2", "-1", " ", ".jpg", ".JPG", ".png", ".ico,3", ".svg", ".cbz", ".Pdf", ".mp4", ".WEBM", ".gif" };
		std::string text;
		for (int i = below(5); i >= 0; --i)
			text += PARTS[below(std::size(PARTS))];
		return text;
	}

	int length()
	{
		static const int LENGTHS[] = { 0, -1, 1, 255, 256, 257, 1920 };
		return below(2) == 0 ? LENGTHS[below(std::size(LENGTHS))] : below(700);
	}

	EsTextureMemory memory(const OldTextureMemory::Texture& texture)
	{
		const bool isKept = texture.mReloadable && !texture.mIsExternalDataRGBA && texture.mLinear && !texture.mTile;
		const EsPixels size = { texture.width, texture.height };
		return { size, texture.mDataRGBA, texture.mTextureID, texture.mMipmapped, es_texture_needs_smaller_copies(view(texture.mPath), size, isKept) };
	}

	size_t released = 0;

	void checkMemory()
	{
		std::vector<OldTextureMemory::Texture> textures;
		for (int i = below(12); i > 0; --i)
		{
			const auto rarely = [] { return below(4) == 0; };
			textures.push_back({ path(), length(), length(), rarely(), below(2) == 0, below(2) == 0, !rarely(), rarely(), !rarely(), rarely(), rarely() });
		}

		for (uint8_t type = 0; type < 4; ++type)
		{
			const auto old = static_cast<OldTextureMemory::MemoryUsageType>(type);
			size_t total = 0;
			std::vector<size_t> sizes;
			for (const auto& texture : textures)
			{
				const size_t now = es_texture_memory(memory(texture), type);
				check(texture.getMemoryUsage(old) == now, "memory of " + texture.mPath + ", type " + std::to_string(type));
				total += now;
				sizes.push_back(texture.mReloadable && !texture.mRequired && texture.isLoaded() ? now : 0);
			}

			// Others can be out of the list
			total += below(3) * 1000;
			// Often what stays without some of them
			size_t limit = generator() % (total + 1000);
			if (below(2) == 0)
			{
				limit = total;
				for (size_t i = sizes.size(), count = below(4); i-- > 0 && count > 0; --count)
					limit -= sizes[i];
			}
			std::vector<size_t> now;
			es_textures_to_release({ sizes.data(), sizes.size() }, total, limit, &now, [](void* out, size_t index) { static_cast<std::vector<size_t>*>(out)->push_back(index); });
			check(OldTextureMemory::cleanup(textures, old, total, limit) == now, "release of " + std::to_string(textures.size()) + " textures");
			released += now.size();
		}
	}

	void checkSource()
	{
		static const char* KINDS[] = { "picture", "svg", "cbz", "pdf", "video" };
		const std::string file = path();
		const auto old = OldTextureMemory::source(file);
		const auto now = es_texture_source(view(file));
		check(old.kind == KINDS[static_cast<int>(now.kind)] && (now.kind > EsTextureKind::Drawing || (old.path == file.substr(0, now.length) && old.subImageIndex == now.index)), "source " + file);
	}

	void checkCover()
	{
		std::vector<std::string> names;
		for (int i = below(8); i > 0; --i)
			names.push_back(path());
		std::vector<EsText> views;
		for (const auto& name : names)
			views.push_back(view(name));

		const int now = es_comic_cover({ views.data(), views.size() });
		// Two names that only differ by their case have no order
		check(OldTextureMemory::toLower(OldTextureMemory::cover(names)) == (now < 0 ? "" : OldTextureMemory::toLower(names.at(now))), "cover");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 100000; ++i)
	{
		checkMemory();
		checkSource();
		checkCover();
	}
	check(released > 100000, "enough textures to release: " + std::to_string(released));

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
