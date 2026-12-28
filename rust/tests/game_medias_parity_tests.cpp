// Looks for the pictures and the videos of the same games with the Rust code and with the C++ code that it replaced
// (reference/OldGameMedias.h), in folders made for the test, then compares. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_game_medias.h"
#include "reference/OldGameMedias.h"
#include "utils/RustText.h"

#include <cstdio>
#include <cstdlib>
#include <random>
#include <unistd.h>

namespace
{
	using Utils::RustText::view;

	std::mt19937_64 generator(20261229);   // always the same data, so a failure can be reproduced
	size_t failures = 0;

	size_t below(size_t count)
	{
		return generator() % count;
	}

	std::string pick(const std::vector<std::string>& from)
	{
		return from[below(from.size())];
	}

	void check(bool isSame, const char* what, const std::string& of)
	{
		if (!isSame && ++failures <= 10)
			printf("%s: %s\n", what, of.c_str());
	}

	bool exists(const std::string& path)
	{
		std::error_code error;
		return std::filesystem::exists(path, error);
	}

	const std::vector<std::string> NAMES = { "Game", "A game (Europe)", "Zelda : l'été", "ドラゴン", "a.b", "", "x-video", "50% [!]" };
	const std::vector<std::string> KINDS = { "", "image", "thumb", "marquee", "video" };
	const std::vector<std::string> EXTENSIONS = { ".png", ".PNG", ".jpg", ".Jpeg", ".gif", ".webp", ".svg", ".mp4", ".mkv", ".mp3", ".OGG", ".669", ".it",
		".pdf", ".PDF", ".p8", ".P8", ".zip", ".", "", ".png.p8", ".p8.png" };

	// One of the files of each game can be there, in both folders
	void fill(const std::string& folder)
	{
		std::filesystem::remove_all(folder);
		for (const char* medias : { "/images/", "/videos/" })
		{
			std::filesystem::create_directories(folder + medias);
			for (const auto& name : NAMES)
				for (const auto& kind : KINDS)
					for (const char* extension : { ".png", ".jpg", ".mp4" })
						if (below(6) == 0)
							std::ofstream(folder + medias + name + (kind.empty() ? "" : "-" + kind) + extension) << "x";
		}
		for (const auto& extension : EXTENSIONS)
		{
			static const std::string signature = "\x89PNG\r\n\x1a\n";
			if (below(4) != 0)
				std::ofstream(folder + "/rom" + extension) << (below(3) == 0 ? "pico-8 cartridge" : signature.substr(0, below(2) == 0 ? 8 : below(9))) << (below(2) == 0 ? "more" : "");
		}
	}

	void compareFiles(const std::string& folder)
	{
		for (const auto& name : NAMES)
			for (const auto& kind : KINDS)
			{
				const auto extensions = kind == "video" ? std::vector<std::string>{ ".mp4" } : std::vector<std::string>{ ".png", ".jpg" };
				std::string path;
				es_game_media_beside(view(folder), view(name), view(kind), false, &path, Utils::RustText::append);
				check(path == old_medias::findLocalArt(folder, name, kind, extensions, exists), "beside", name + "-" + kind);
			}

		for (const auto& extension : EXTENSIONS)
		{
			const std::string rom = folder + "/rom" + extension;
			for (const char* system : { "pico8", "snes" })
				check(es_game_is_own_picture(view(rom), std::string(system) == "pico8") == old_medias::isOwnPicture(rom, system), "own picture", rom);

			for (const bool drawsBooks : { false, true })
			{
				const std::string shown[] = { rom, ":/pdf.jpg", ":/mp3.jpg" };
				check(shown[es_game_viewed(view(rom), drawsBooks)] == old_medias::viewedImage(rom, drawsBooks), "viewed", rom);
			}
		}
	}

	void compareLists(const std::string& folder)
	{
		std::vector<std::string> files;
		for (size_t count = below(8); count > 0; count--)
			files.push_back(below(6) == 0 ? "" : folder + "/rom" + pick(EXTENSIONS));

		std::vector<EsText> texts;
		texts.reserve(files.size());
		for (const auto& file : files)
			texts.push_back(view(file));

		std::vector<std::string> pictures;
		es_game_media_pictures({ texts.data(), texts.size() }, false, &pictures, Utils::RustText::addItem);
		check(pictures == old_medias::getFileMedias(files, exists), "pictures", folder);
		check(es_game_has_other_media({ texts.data(), texts.size() }, false) == old_medias::hasOtherMedia(files, exists), "other medias", folder);
	}
}   // namespace

int main()
{
	const std::string folder = (std::filesystem::temp_directory_path() / ("es-medias-" + std::to_string(getpid()))).string();
	for (int round = 0; round < 60; round++)
	{
		fill(folder);
		compareFiles(folder);
		for (int i = 0; i < 300; i++)
			compareLists(folder);
	}
	std::filesystem::remove_all(folder);

	printf("60 folders, 18000 lists of files, %zu different\n", failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
