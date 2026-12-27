// Compares the size of the pictures and the changes of their pixels in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldPictures.h"

#include "es_rust.h"

#include <array>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	// Exactly the same numbers
	void check(bool same, const char* what, const std::string& old, const std::string& now)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n--- old: %s\n--- new: %s\n", what, old.c_str(), now.c_str());
	}

	void check(const char* what, const Vector2i& old, const EsPixels& now)
	{
		check(old.x() == now.width && old.y() == now.height, what, std::to_string(old.x()) + " x " + std::to_string(old.y()),
		    std::to_string(now.width) + " x " + std::to_string(now.height));
	}

	void check(const char* what, const Vector2f& old, const EsArea& now)
	{
		check(old.x() == now.width && old.y() == now.height, what, std::to_string(old.x()) + " x " + std::to_string(old.y()),
		    std::to_string(now.width) + " x " + std::to_string(now.height));
	}

	// Often equal or close to another one, or very small
	int length()
	{
		switch (below(5))
		{
		case 0:
			return static_cast<int>(below(4));
		case 1:
			return 1918 + static_cast<int>(below(5));
		case 2:
			return static_cast<int>(below(20000));
		default:
			return static_cast<int>(below(2500));
		}
	}

	float decimals()
	{
		return below(2) == 0 ? 0.0f : static_cast<float>(below(1000)) / 1000.0f;
	}

	void sizes()
	{
		const Vector2i picture(length(), length());
		const Vector2f area(static_cast<float>(picture.x()) + decimals(), static_cast<float>(picture.y()) + decimals());
		const Vector2f max(static_cast<float>(length()) + decimals(), static_cast<float>(length()) + decimals());
		const bool covers = below(2) == 0;
		const EsPictureLimit limit = { max.x(), max.y(), covers };
		const MaxSizeInfo maxSize(max, covers);
		const Vector2i screen = below(8) == 0 ? Vector2i(0, 0) : below(2) == 0 ? Vector2i(1920, 1080) : Vector2i(640, 480);
		const EsPixels pixels = { picture.x(), picture.y() };

		check("picture", OldPictures::adjustPictureSizeF(area.x(), area.y(), max.x(), max.y(), covers), es_picture_fit({ area.x(), area.y() }, limit));
		check("whole pixels", OldPictures::adjustPictureSize(picture, Vector2i(max.x(), max.y()), covers),
		    es_picture_fit_pixels(pixels, { static_cast<int>(max.x()), static_cast<int>(max.y()) }, covers));

		// Without a pixel left, the old code gave up, then the other decoder kept the whole picture
		Vector2i kept = OldPictures::getRasterOutputSize(picture, &maxSize, screen);
		if (kept.x() <= 0 || kept.y() <= 0)
			kept = picture;
		check("kept size", kept, es_picture_kept_size(pixels, limit, { screen.x(), screen.y() }));

		// A drawing has a size: ES checks it before
		const Vector2f own(area.x() + 0.5f, area.y() + 0.5f);
		Vector2f asked = below(2) == 0 ? Vector2f(0, 0) : Vector2f(static_cast<float>(length()) + decimals(), static_cast<float>(length()) + decimals());
		const EsArea askedArea = { asked.x(), asked.y() };
		const bool isLimited = below(4) != 0 && !maxSize.empty();
		const MaxSizeInfo& drawingLimit = isLimited ? maxSize : MaxSizeInfo::Empty;
		const Vector2f size = OldPictures::svgSourceSize(own.x(), own.y(), asked, drawingLimit);
		const EsArea newSize = es_drawing_size({ own.x(), own.y() }, asked.empty() ? nullptr : &askedArea, isLimited ? &limit : nullptr);
		check("drawing", size, newSize);
		check("pixels of a drawing", OldPictures::svgRasterSize(own.x(), own.y(), size, drawingLimit, screen),
		    es_drawing_pixels({ own.x(), own.y() }, newSize, isLimited ? &limit : nullptr, { screen.x(), screen.y() }));
	}

	void number(std::string& out, uint32_t value)
	{
		for (int shift = 24; shift >= 0; shift -= 8)
			out += static_cast<char>(value >> static_cast<unsigned int>(shift));
	}

	std::string png()
	{
		static const uint32_t GAMMAS[] = { 0, 1, 999, 1000, 22727, 40000, 43000, 43182, 43183, 45455, 47847, 47848, 50000, 100000, 220000, 1000000, 1000001, 0xffffffff };
		std::string file = "\x89PNG\r\n\x1a\n";
		number(file, 13);
		file += "IHDR" + std::string(8, '\1') + (below(6) == 0 ? '\x10' : '\x08') + std::string(8, '\0');
		for (size_t count = below(4); count > 0; --count)
		{
			static const char* KINDS[] = { "gAMA", "gAMA", "gAMA", "tEXt", "PLTE", "IDAT" };
			const size_t size = below(4) == 0 ? below(9) : 4;
			number(file, below(20) == 0 ? 0xfffffff0 : static_cast<uint32_t>(size));
			file += KINDS[below(std::size(KINDS))];
			std::string content;
			number(content, below(3) == 0 ? static_cast<uint32_t>(below(1100000)) : GAMMAS[below(std::size(GAMMAS))]);
			content.resize(size, 'x');
			file += content + "crc.";
		}
		return below(4) == 0 ? file.substr(0, 8 + below(file.size() - 7)) : file;
	}

	void colors()
	{
		const std::string file = png();
		const auto* data = reinterpret_cast<const unsigned char*>(file.data());
		std::array<unsigned char, 256> old{};
		std::array<unsigned char, 256> now{};
		const int kind = OldPictures::colors(data, file.size(), old.data());
		const int newKind = es_png_colors({ data, file.size() }, now.data());
		check(kind == newKind && old == now, "colors", std::to_string(kind), std::to_string(newKind));
	}

	void rows()
	{
		const size_t width = below(9);
		const size_t height = below(9);
		std::vector<unsigned char> old(width * height * 4);
		for (auto& byte : old)
			byte = static_cast<unsigned char>(below(256));
		auto now = old;
		OldPictures::flipPixelsVert(old.data(), width, height);
		es_picture_flip(now.data(), width, height);
		check(old == now, "rows", std::to_string(width), std::to_string(height));
	}
}   // namespace

const MaxSizeInfo MaxSizeInfo::Empty;

int main()
{
	for (int i = 0; i < 400000; ++i)
		sizes();
	for (int i = 0; i < 40000; ++i)
	{
		colors();
		rows();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
