// Finds the collections of the same themes and settings with the Rust code and with the C++ code that it replaced
// (reference/OldCollectionSystems.h), then compares. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_collection_systems.h"
#include "reference/OldCollectionSystems.h"
#include "utils/RustText.h"

#include <cstdio>
#include <cstdlib>
#include <random>
#include <unistd.h>

namespace
{
	using Utils::RustText::addItem;
	using Utils::RustText::append;
	using Utils::RustText::view;

	std::mt19937_64 generator(20261234);   // always the same data, so a failure can be reproduced
	size_t failures = 0;

	size_t below(size_t count)
	{
		return generator() % count;
	}

	bool either()
	{
		return below(2) == 0;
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

	const std::vector<std::string> NAMES = { "nes", "snes", "auto-favorites", ".hidden", "Mes jeux", "été", "a.b", "custom-collections" };

	void compareTheme(const std::string& folder)
	{
		std::filesystem::remove_all(folder);
		std::filesystem::create_directories(folder);
		for (const auto& name : NAMES)
			if (either())
			{
				std::filesystem::create_directories(folder + "/" + name);
				if (below(3) != 0)
					std::ofstream(folder + "/" + name + "/theme.xml") << "<theme/>";
			}
		if (either())
			std::ofstream(folder + "/file") << "x";
		if (either())
			std::filesystem::create_directory_symlink(folder + "/" + pick(NAMES), folder + "/link");
		if (below(3) != 0)
		{
			std::ofstream info(folder + "/collections.info");
			for (size_t count = below(8); count > 0; count--)
				info << pick({ "# comment", ";x", "/y", "", "racing", " space", "nes", "crlf\r", "z#" }) << (count == 1 && either() ? "" : "\n");
		}

		const std::string path = below(20) == 0 ? folder + "/none" : folder;
		const auto old = OldCollectionSystems::systemsFromTheme(path);
		std::vector<std::string> names;
		es_collections_of_theme(view(path), false, &names, addItem);
		check(names == old, "theme", path);

		// The themes of the systems are the ones that were written
		std::vector<std::string> written;
		std::ofstream file(folder + "/es_systems.cfg");
		file << "<?xml version=\"1.0\"?>\n<systemList>\n";
		for (size_t count = below(5); count > 0; count--)
		{
			const bool hasTheme = below(4) != 0;
			written.push_back(hasTheme ? pick(NAMES) : "");
			file << "\t<system><name>x</name>" << (hasTheme ? "<theme>" + written.back() + "</theme>" : "") << "</system>\n";
		}
		const bool isBroken = below(5) == 0;
		file << (isBroken ? "<system>" : "</systemList>\n");
		file.close();
		std::vector<std::string> themes;
		es_system_themes(view(folder + "/es_systems.cfg"), &themes, addItem);
		check(themes == (isBroken ? std::vector<std::string>() : written), "themes of the systems", folder);
	}

	void compareRules()
	{
		static const std::vector<std::string> EXTENSIONS = { "zip", "ISO", "", "7z", "m3u", "p8.png" };
		std::string hidden;
		for (size_t count = below(4); count > 0; count--)
			hidden += (hidden.empty() ? "" : ";") + pick(EXTENSIONS);
		const std::string file = pick({ "game", "a.b", "" }) + pick({ "", "." }) + pick({ "zip", "iso", "ZIP", "", "png", "7Z" });
		check(es_extension_is_hidden(view(hidden), view(file)) == OldCollectionSystems::isExtensionHidden(hidden, file), "extension", hidden + " " + file);

		const std::string grouping = pick({ "", "true", "false", "auto" });
		const OldCollectionSystems::Shown shown = { either(), either(), either(), either(), either(), either(), grouping };
		const EsShownCollection same = { shown.isCustom, shown.isPart, shown.hasTheme, shown.hasLogo, shown.showsEmpty, shown.isEmpty, view(grouping) };
		check(static_cast<int>(es_collection_place(&same)) == static_cast<int>(OldCollectionSystems::place(shown)), "place", grouping);

		const std::string name = pick({ "favorites", "recent", "all", "Favorites", "mine" });
		const std::string played = pick({ "", "0", "1", "12", "00", "x" });
		const bool isThere = either();
		const bool isFavorite = either();
		const bool canBeAdded = either();
		check(static_cast<int>(es_collection_follow(view(name), isThere, isFavorite, view(played), canBeAdded)) ==
		          static_cast<int>(OldCollectionSystems::follow(name, isThere, isFavorite, played, canBeAdded)),
		    "change", name + " " + played);

		std::string setting;
		for (size_t count = below(5); count > 0; count--)
			setting += pick({ "a", "b", "b", "é", "", "a b" }) + pick({ ",", ",", "" });
		const std::string removed = pick({ "a", "b", "", "é", "z" });
		std::string rest;
		if (!es_setting_without(view(setting), view(removed), &rest, append))
			rest = setting;
		check(rest == OldCollectionSystems::without(setting, removed), "setting", setting + " " + removed);
	}
}   // namespace

int main()
{
	const std::string folder = (std::filesystem::temp_directory_path() / ("es-collection-systems-" + std::to_string(getpid()))).string();
	for (int i = 0; i < 2000; i++)
		compareTheme(folder);
	std::filesystem::remove_all(folder);
	for (int i = 0; i < 200000; i++)
		compareRules();

	printf("2000 themes, 200000 collections, %zu different\n", failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
