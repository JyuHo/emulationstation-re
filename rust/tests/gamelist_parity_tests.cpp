// Compares how the lists of games are changed in Rust with the C++ code it replaced (reference/): the games that
// changed, those that are gone, and their medias. Rust changes gamelist.xml itself, and the old code a document.
// Built with -DES_TESTS=ON, run with ctest.
//
// The games are made up, in a temporary folder.

#include "es_rust_gamelist.h"
#include "reference/OldGamelists.h"

#include "GameVersions.h"
#include "MetaDataInternal.h"
#include "Paths.h"
#include "Settings.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <random>

// What the fields need from the rest of ES
namespace
{
	std::map<std::string, std::string> settings;
}   // namespace

bool Settings::_ClockMode12 = false;
bool Settings::_UseFileCache = false;
bool Settings::_PreloadMedias = false;
Settings::Settings() {}

Settings* Settings::getInstance()
{
	static Settings instance;
	return &instance;
}

std::string Settings::getString(const std::string& name)
{
	return settings[name];
}

bool Settings::getBool(const std::string& name)
{
	return settings[name] == "yes";
}

bool Settings::setBool(const std::string& name, bool value)
{
	settings[name] = value ? "yes" : "";
	return true;
}

Paths* Paths::_instance = nullptr;
Paths::Paths() {}

std::string& Paths::getHomePath()
{
	static std::string home = "/home/me";
	return home;
}

void GameVersions::invalidate() {}

namespace
{
	using OldGamelists::FileData;
	using Utils::RustText::text;
	using Utils::RustText::view;
	using Utils::Xml::Document;
	using Utils::Xml::Node;

	int failures = 0;
	int saved = 0;                      // medias that the old code removed though a game had them
	std::mt19937 generator(20261224);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	void check(const std::string& old, const std::string& now, const std::string& what)
	{
		if (old != now && ++failures <= 10)
			printf("FAILED %s\n--- old\n%s\n--- new\n%s\n", what.c_str(), old.c_str(), now.c_str());
	}

	std::string described(const Node& list)
	{
		std::string out;
		for (Node game = list.firstChild(); game; game = game.next())
		{
			out += "<" + game.name();
			for (const auto& [name, value] : game.attributes())
				out += " " + name + "=" + value;
			out += ">\n";
			for (Node field = game.firstChild(); field; field = field.next())
				out += "  " + field.name() + ":" + field.text() + "\n";
		}
		return out;
	}

	std::string joined(const std::set<std::string>& texts)
	{
		std::string out;
		for (const auto& text : texts)
			out += text + "\n";
		return out;
	}

	std::string whole(const std::string& path, const std::string& folder)
	{
		return Utils::FileSystem::getCanonicalPath(Utils::FileSystem::resolveRelativePath(path, folder, true));
	}

	EsGamelistHost host()
	{
		const auto canonical = [](EsText path, EsText folder, void* out, EsAppend append)
		{
			const std::string found = whole(text(path), text(folder));
			append(out, view(found).data, found.size());
		};
		return { MetaDataDetail::host(), canonical, [](uint8_t, EsText) {}, false };
	}

	using Games = std::vector<std::unique_ptr<FileData>>;

	std::vector<EsGamelistGame> given(const std::vector<FileData*>& games)
	{
		std::vector<EsGamelistGame> all;
		for (const FileData* game : games)
			all.push_back({ game->fields.fields(), view(game->path), view(game->path), view(game->name), game->type == OldGamelists::FOLDER });
		return all;
	}

	// Each way starts again from the same text
	void compare(const std::string& xml, const std::vector<FileData*>& games, OldGamelists::SystemData system, const std::string& what)
	{
		const EsGamelistHost disk = host();
		const std::string data = system.folder + "/.data";
		const EsGamelists lists{ view("nes"), view(system.folder), view(system.folder), view(data), &disk };
		const auto all = given(games);
		const EsGamelistGames items = { all.data(), all.size() };
		const std::string file = system.folder + "/gamelist.xml";

		const auto both = [&](const std::string& way, auto old, auto now)
		{
			Document before;
			Document after;
			std::string error;
			before.parse(xml, error);
			const Node oldList = before.root().child("gameList");
			old(oldList);
			std::ofstream(file) << xml;
			now();
			after.read(file, error);
			check(described(oldList), described(after.root().child("gameList")), way + " of " + what);
			std::filesystem::remove(file);
			std::filesystem::remove(file + ".old");
		};

		both("update", [&](const Node& list)
		    { OldGamelists::update(list, games, &system); }, [&]
		    { es_gamelists_update(&lists, items); });

		// For a game that was not read from a list, the old code wrote relative paths instead of whole ones
		const bool areRead = std::ranges::all_of(games, [](const FileData* game)
		    { return !game->fields.getRelativeRootPath().empty(); });
		for (const bool fullPaths : { false, true })
			for (size_t i = 0; i < games.size() && (areRead || !fullPaths); ++i)
			{
				Document before;
				Document after;
				Node list = before.root().appendChild("gameList");
				const bool isAdded = OldGamelists::addFileDataNode(list, games[i], games[i]->type == OldGamelists::GAME ? "game" : "folder", &system, fullPaths);
				const std::string alone = system.folder + "/one/game.xml";
				std::string error;
				const bool isWritten = es_gamelists_write_game(&lists, &all[i], view(alone), 12, fullPaths);
				check(isAdded ? "written" : "not written", isWritten ? "written" : "not written", "addition to " + what);
				if (isWritten)
					after.read(alone, error);
				else
					after.root().appendChild("gameList").appendChild("game");
				check(isAdded ? described(list) : "<game>\n", described(after.root().child("gameList")), (fullPaths ? "whole paths of " : "addition to ") + what);
				std::filesystem::remove_all(system.folder + "/one");
			}

		both("pack", [&](const Node& list)
		    { OldGamelists::pack(list, &system); }, [&]
		    { es_gamelists_pack(&lists); });

		// The old code only lists the files to remove
		const auto filesBefore = Utils::FileSystem::getDirContent(system.folder, true);
		std::set<std::string> oldRemoved;
		both("clean", [&](const Node& list)
		    { OldGamelists::clean(list, games, &system, oldRemoved); }, [&]
		    { es_gamelists_clean(&lists, {}, items); });

		// It also removed the medias that were not yet in the list
		for (const FileData* game : games)
			for (const auto& field : MetaDataList::getMDD())
				if (field.type == MD_PATH && !game->fields.get(field.id, false).empty())
					saved += static_cast<int>(oldRemoved.erase(whole(game->fields.get(field.id, false), system.folder)));

		std::set<std::string> removed;
		for (const std::string& path : filesBefore)
			if (!std::filesystem::exists(path))
				removed.insert(path);
		check(joined(oldRemoved), joined(removed), "files removed for " + what);
	}

	class TemporaryFolder
	{
	  public:
		TemporaryFolder()
		{
			std::string name = (std::filesystem::temp_directory_path() / "es-gamelist-XXXXXX").string();
			mPath = mkdtemp(name.data());
		}

		~TemporaryFolder()
		{
			std::error_code error;
			std::filesystem::remove_all(mPath, error);
		}

		void create(const std::string& name) const
		{
			std::filesystem::create_directories((mPath / name).parent_path());
			std::ofstream(mPath / name) << "x";
		}

		std::string path() const
		{
			return mPath.string();
		}

	  private:
		std::filesystem::path mPath;
	};

	const std::vector<std::string> NAMES = { "Mario", "Zelda", "Metroid", "sub/Kirby", "F & G <1>", "\xC3\xA9t\xC3\xA9" };
	const std::vector<std::string> SUFFIXES = { "-image", "-thumb", "-marquee", "-video", "-fanart", "-boxback", "-box", "-wheel", "-titleshot", "-manual", "-magazine", "-map", "-cartridge", "-other", "" };
	const std::vector<std::string> FOLDERS = { "images", "Images", "videos", "manuals", "magazines", "downloaded_images", "media/images", "sub/images", "other" };
	const std::vector<std::string> EXTENSIONS = { ".png", ".jpg", ".mp4", ".pdf", ".cbz", ".txt", ".XML", ".webp" };

	std::string mediaName()
	{
		static const std::vector<std::pair<std::string, std::string>> usual = { { "images", ".jpg" }, { "images", ".png" }, { "videos", ".mp4" }, { "manuals", ".pdf" }, { "manuals", ".cbz" }, { "magazines", ".pdf" } };
		const auto& [folder, extension] = usual[below(usual.size())];
		const std::string name = Utils::FileSystem::getFileName(NAMES[below(NAMES.size())]) + SUFFIXES[below(SUFFIXES.size())];
		return below(3) ? folder + "/" + name + extension : FOLDERS[below(FOLDERS.size())] + "/" + name + EXTENSIONS[below(EXTENSIONS.size())];
	}

	std::string mediaValue(const std::string& folder)
	{
		static const std::vector<std::string> others = { "", ".", "./missing.png", "/etc/passwd", "~/a.png", "./images/../images/a.png" };
		return below(5) ? (below(4) ? "./" : folder + "/") + mediaName() : others[below(others.size())];
	}

	void fill(const auto& set, const std::string& folder)
	{
		for (const auto& field : MetaDataList::getMDD())
			if (field.id != MetaDataId::GenreIds && below(field.type == MD_PATH ? 4 : 12) == 0)
				set(field, field.type == MD_PATH ? mediaValue(folder) : std::string(below(3) ? "text" : "0"));
	}

	void testMadeUp(int count)
	{
		for (int i = 0; i < count; i++)
		{
			const TemporaryFolder disk;
			const std::string folder = disk.path();
			for (const std::string& name : NAMES)
				if (below(3))
					disk.create(name + ".zip");
			for (size_t media = below(25); media > 0; media--)
				disk.create(mediaName());

			const bool areRead = below(2);
			Games owned;
			std::vector<FileData*> games;
			for (const std::string& name : NAMES)
			{
				if (below(3) == 0)
					continue;
				auto game = std::make_unique<FileData>();
				game->type = below(8) ? OldGamelists::GAME : OldGamelists::FOLDER;
				game->path = folder + "/" + name + ".zip";
				game->name = Utils::FileSystem::getFileName(name);
				game->fields = MetaDataList(game->type == OldGamelists::GAME ? GAME_METADATA : FOLDER_METADATA);
				Document empty;
				if (areRead)
					game->fields.loadFromXML(GAME_METADATA, empty.root().appendChild("game"), folder);
				game->fields.set(MetaDataId::Name, below(2) ? game->name : "Another name");
				if (below(2))
					fill([&game](const MetaDataDecl& field, const std::string& value)
					    { if (field.id != MetaDataId::Name) game->fields.set(field.id, value); }, folder);
				games.push_back(game.get());
				owned.push_back(std::move(game));
			}
			if (below(5) == 0)
			{
				auto root = std::make_unique<FileData>();
				root->type = OldGamelists::FOLDER;
				root->path = folder;
				root->name = "root";
				root->fields.set(MetaDataId::Desc, "text");
				games.push_back(root.get());
				owned.push_back(std::move(root));
			}

			Document document;
			Node list = document.root().appendChild("gameList");
			for (size_t node = below(9); node > 0; node--)
			{
				Node game = list.appendChild(below(6) ? "game" : "folder");
				const std::string name = NAMES[below(NAMES.size())] + ".zip";
				if (below(10))
					game.appendChild("path").setText((below(4) ? "./" : (below(2) ? folder + "/" : folder + "/./")) + name);
				if (below(3))
					game.appendChild("name").setText(name);
				fill([&game](const MetaDataDecl& field, const std::string& value)
				    { game.appendChild(field.key).setText(value); }, folder);
				if (below(4) == 0)
					game.appendChild("mine").setText("kept");
			}
			const std::string file = folder + "/list.txt";
			document.save(file);
			std::ifstream stream(file);
			const std::string xml{ std::istreambuf_iterator<char>(stream), {} };
			compare(xml, games, { folder }, "list " + std::to_string(i));
		}
		printf("%d lists, where the old code removed %d medias in use\n", count, saved);
		check("some", saved > 0 ? "some" : "none", "medias in use");
	}
}   // namespace

int main()
{
	MetaDataList::initMetadata();

	testMadeUp(400);

	printf("%s\n", failures == 0 ? "OK" : "FAILED");
	return failures == 0 ? 0 : 1;
}
