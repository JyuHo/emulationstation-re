// Compares how the lists of games are changed in Rust with the C++ code it replaced (reference/): the games that
// changed, those that are gone, and their medias. Built with -DES_TESTS=ON, run with ctest.
//
// The games are made up, in a temporary folder. With gamelist.xml files as arguments, it also reads them, without
// changing them nor their medias.

#include "es_rust.h"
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
	int saved = 0;   // medias that the old code removed though a game had them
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
		return { MetaDataDetail::host(), canonical, [](EsText) {} };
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
		const EsText folder = view(system.folder);
		const EsGamelistHost disk = host();
		const auto all = given(games);
		const EsGamelistGames items = { all.data(), all.size() };
		const auto both = [&](const std::string& way, auto old, auto now)
		{
			Document before;
			Document after;
			std::string error;
			before.parse(xml, error);
			after.parse(xml, error);
			Node oldList = before.root().child("gameList");
			Node newList = after.root().child("gameList");
			const std::string oldResult = old(oldList);
			const std::string newResult = now(newList);
			check(oldResult + "\n" + described(oldList), newResult + "\n" + described(newList), way + " of " + what);
		};

		both("update", [&](const Node& list)
		    { return std::to_string(OldGamelists::update(list, games, &system)); }, [&](const Node& list)
		    { return std::to_string(es_gamelist_update(list.document(), list.index(), items, folder, &disk)); });

		// For a game that was not read from a list, the old code wrote relative paths instead of whole ones
		const bool areRead = std::ranges::all_of(games, [](const FileData* game)
		    { return !game->fields.getRelativeRootPath().empty(); });
		for (const bool fullPaths : { false, true })
		{
			if (fullPaths && !areRead)
				continue;
			both(fullPaths ? "whole paths" : "addition", [&](Node list)
			    {
				std::string added;
				for (FileData* game : games)
					added += OldGamelists::addFileDataNode(list, game, game->type == OldGamelists::GAME ? "game" : "folder", &system, fullPaths) ? "+" : "-";
				return added; }, [&](const Node& list)
			    {
				std::string added;
				for (const auto& game : all)
					added += es_gamelist_add(list.document(), list.index(), &game, folder, fullPaths ? &folder : nullptr, &disk.fields) ? "+" : "-";
				return added; });
		}

		both("pack", [&](const Node& list)
		    { return OldGamelists::pack(list, &system) ? "changed" : "same"; }, [&](const Node& list)
		    {
			auto files = Utils::FileSystem::getDirContent(system.folder, true);
			std::vector<EsText> paths;
			for (auto& file : files)
				paths.push_back(view(file = Utils::FileSystem::getCanonicalPath(file)));
			return es_gamelist_pack(list.document(), list.index(), { paths.data(), paths.size() }, folder, &disk) ? "changed" : "same"; });

		std::set<std::string> oldRemoved;
		std::vector<std::string> kept;
		both("clean", [&](const Node& list)
		    { return OldGamelists::clean(list, games, &system, oldRemoved) ? "changed" : "same"; }, [&](const Node& list)
		    { return es_gamelist_clean(list.document(), list.index(), items, folder, &disk, &kept, Utils::RustText::addItem) ? "changed" : "same"; });

		// The old code also removed the medias that were not yet in the list
		for (const FileData* game : games)
			for (const auto& field : MetaDataList::getMDD())
				if (field.type == MD_PATH && !game->fields.get(field.id, false).empty())
					saved += static_cast<int>(oldRemoved.erase(whole(game->fields.get(field.id, false), system.folder)));

		std::set<std::string> removed;
		for (const std::string& file : Utils::FileSystem::getDirContent(system.folder, true))
			if (es_gamelist_is_media(view(file), folder) && std::ranges::find(kept, whole(file, system.folder)) == kept.cend() && !Utils::FileSystem::isDirectory(file))
				removed.insert(file);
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

	void testFile(const std::string& path)
	{
		std::ifstream stream(path);
		const std::string xml{ std::istreambuf_iterator<char>(stream), {} };
		Document document;
		std::string error;
		document.parse(xml, error);
		OldGamelists::SystemData system = { Utils::FileSystem::getParent(path) };

		Games owned;
		std::vector<FileData*> games;
		std::set<std::string> known;
		for (Node node = document.root().child("gameList").firstChild(); node; node = node.next())
		{
			auto game = std::make_unique<FileData>();
			game->type = node.name() == "folder" ? OldGamelists::FOLDER : OldGamelists::GAME;
			game->path = whole(node.child("path").text(), system.folder);
			game->name = Utils::FileSystem::getStem(game->path);
			game->fields.loadFromXML(GAME_METADATA, node, system.folder);
			if (!Utils::FileSystem::exists(game->path) || !known.insert(game->path).second)
				continue;
			games.push_back(game.get());
			owned.push_back(std::move(game));
		}
		compare(xml, games, system, path);
		printf("%s: %d games\n", path.c_str(), static_cast<int>(games.size()));
	}
}   // namespace

int main(int argc, char** argv)
{
	MetaDataList::initMetadata();

	testMadeUp(argc > 1 ? 20 : 400);
	for (int i = 1; i < argc; i++)
		testFile(argv[i]);

	printf("%s\n", failures == 0 ? "OK" : "FAILED");
	return failures == 0 ? 0 : 1;
}
