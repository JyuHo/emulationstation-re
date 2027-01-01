// Asks the Rust code and the C++ code that it replaced the genre queries, the folder display rules
// and the save state decisions on synthetic models, then compares. Built with -DES_TESTS=ON, run
// with ctest.

#include "es_rust.h"
#include "es_rust_folder_display.h"
#include "es_rust_genre_query.h"
#include "es_rust_save_state.h"
#include "utils/RustText.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace
{
	using Utils::RustText::append;
	using Utils::RustText::text;
	using Utils::RustText::view;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& what)
	{
		if (!condition && ++failures <= 30)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, what.c_str());
	}

#define CHECK(x, what) check((x), #x, __LINE__, (what))

	std::mt19937_64 generator(20270101);

	std::string randomText(int size, bool allowNul = false)
	{
		static const std::string alphabet = "abcXYZ 012._-/\\\xc3\xa9\xff\xfe";
		std::string out;
		for (int i = 0; i < size; ++i)
		{
			if (allowNul && generator() % 17 == 0)
				out.push_back('\0');
			else
				out.push_back(alphabet[generator() % alphabet.size()]);
		}
		return out;
	}

	std::vector<std::string> splitText(const std::string& input, uint8_t separator, bool skipEmpty)
	{
		std::vector<std::string> parts;
		es_text_split(view(input), separator, skipEmpty, &parts, Utils::RustText::addItem);
		return parts;
	}

	int32_t toInteger(const std::string& value)
	{
		return es_text_to_integer(view(value));
	}

	std::string joinOld(const std::vector<std::string>& items, const std::string& separator)
	{
		std::string data;
		for (const std::string& line : items)
		{
			if (!data.empty())
				data += separator;
			data += line;
		}
		return data;
	}
}   // namespace

// ---------------------------------------------------------------------------
// Genres: Genres.cpp / GenresQuery.cpp / GameGenre.cpp
// ---------------------------------------------------------------------------
namespace genre_old
{
	struct Node
	{
		int id = 0;
		int parentId = 0;
		std::array<std::string, 6> names;
		Node* parent = nullptr;
		std::vector<Node*> children;
	};

	struct Model
	{
		std::deque<Node> nodes;
		std::unordered_map<int, Node*> map;
		std::string gameIds;
		std::string language = "fr_FR";
		int languageCalls = 0;
		int lookups = 0;

		void link()
		{
			map.clear();
			for (Node& node : nodes)
			{
				node.parent = nullptr;
				node.children.clear();
			}
			for (Node& node : nodes)
				map[node.id] = &node;

			for (Node& node : nodes)
			{
				if (node.parentId == 0)
					continue;
				auto found = map.find(node.parentId);
				if (found == map.cend())
					continue;
				node.parent = found->second;
				if (node.parent->parentId == 0)
					node.parent->children.push_back(&node);
			}
		}
	};

	void genreIds(void* context, void* game, void* out, EsAppend add)
	{
		if (game == nullptr)
			return;
		const Model* model = static_cast<const Model*>(context);
		add(out, reinterpret_cast<const uint8_t*>(model->gameIds.data()), model->gameIds.size());
	}

	void* findGenre(void* context, int32_t id)
	{
		Model* model = static_cast<Model*>(context);
		model->lookups++;
		auto found = model->map.find(id);
		return found != model->map.cend() ? found->second : nullptr;
	}

	int32_t genreId(void*, void* genre)
	{
		Node* node = static_cast<Node*>(genre);
		return node != nullptr ? node->id : 0;
	}

	void* genreParent(void*, void* genre)
	{
		Node* node = static_cast<Node*>(genre);
		return node != nullptr ? node->parent : nullptr;
	}

	void genreNames(void*, void* genre, int32_t language, void* out, EsAppend add)
	{
		Node* node = static_cast<Node*>(genre);
		if (node == nullptr || language < 0 || language >= 6)
			return;
		const std::string& name = node->names[language];
		add(out, reinterpret_cast<const uint8_t*>(name.data()), name.size());
	}

	void language(void* context, void* out, EsAppend add)
	{
		Model* model = static_cast<Model*>(context);
		model->languageCalls++;
		add(out, reinterpret_cast<const uint8_t*>(model->language.data()), model->language.size());
	}

	EsGenresHost host(Model& model)
	{
		return { &model, genreIds, findGenre, genreId, genreParent, genreNames, language };
	}

	std::vector<std::string> filtersNames(const Model& model)
	{
		std::vector<std::string> ret;
		for (const std::string& id : splitText(model.gameIds, ',', true))
		{
			auto found = model.map.find(toInteger(id));
			if (found == model.map.cend())
				continue;
			Node* genre = found->second;
			if (genre->parent != nullptr)
				ret.push_back(std::to_string(genre->parent->id));
			ret.push_back(std::to_string(genre->id));
		}
		return ret;
	}

	std::string localizedName(const Node& node, int locale)
	{
		static const int chosen[6] = { 0, 1, 4, 2, 3, 5 };
		const int index = (locale >= 1 && locale <= 5 && !node.names[chosen[locale]].empty()) ? chosen[locale] : 0;
		return node.names[index];
	}

	std::string stringFromIds(const Model& model, const std::vector<std::string>& ids, bool localized, int locale)
	{
		std::vector<std::string> ret;
		for (const std::string& id : ids)
		{
			auto found = model.map.find(toInteger(id));
			if (found == model.map.cend())
				continue;
			Node* genre = found->second;
			if (genre->parent != nullptr)
			{
				if (localized)
					ret.push_back(localizedName(*genre->parent, locale) + " / " + localizedName(*genre, locale));
				else
					ret.push_back(genre->parent->names[0] + " / " + genre->names[0]);
				continue;
			}
			ret.push_back(localized ? localizedName(*genre, locale) : genre->names[0]);
		}
		return joinOld(ret, ", ");
	}

	bool exists(const Model& model, int id)
	{
		return id > 0 && model.map.find(id) != model.map.cend();
	}

	bool existsForGame(const Model& model, int id)
	{
		const std::string wanted = std::to_string(id);
		for (const std::string& name : filtersNames(model))
			if (name == wanted)
				return true;
		return false;
	}
}   // namespace genre_old

namespace
{
	struct GenreLinkRec
	{
		size_t child;
		size_t parent;
		bool addChild;
	};

	void addGenreLink(void* out, size_t child, size_t parent, bool addChild)
	{
		static_cast<std::vector<GenreLinkRec>*>(out)->push_back({ child, parent, addChild });
	}

	void addText(void* out, const uint8_t* data, size_t length)
	{
		static_cast<std::vector<std::string>*>(out)->emplace_back(reinterpret_cast<const char*>(data), length);
	}

	void testGenres()
	{
		// The cache of the language is shared by getLocalizedName and genreStringFromIds, and read once.
		genre_old::Model cached;
		cached.language = "fr_FR";
		EsGenresHost cachedHost = genre_old::host(cached);
		const EsText names[6] = { view("English"), view("Francais"), view("Deutsch"), view("Espanol"), view("Portugues"), view("Nihongo") };
		CHECK(es_genre_localized_index(&cachedHost, names) == 1, "fr");
		CHECK(cached.languageCalls == 1, "language read once");
		cached.language = "de_DE";
		CHECK(es_genre_localized_index(&cachedHost, names) == 1, "cached fr");
		CHECK(cached.languageCalls == 1, "language kept");
		const EsText missingFrench[6] = { view("English"), view(""), view("Deutsch"), view(""), view(""), view("") };
		CHECK(es_genre_localized_index(&cachedHost, missingFrench) == 0, "fallback to English");
		CHECK(cached.languageCalls == 1, "still kept");
		CHECK(es_genre_localized_index(&cachedHost, nullptr) == 0, "null names");

		// Genres parsed from a file: links and name lookup.
		const std::string path = "/tmp/es-genres-parity-" + std::to_string(static_cast<long long>(std::rand())) + ".xml";
		{
			std::ofstream out(path, std::ios::binary);
			out << "<genres>"
			       "<genre><id>1</id><nom_en>Action</nom_en><nom_fr>Action</nom_fr></genre>"
			       "<genre><id>2</id><parent>1</parent><nom_en>Race</nom_en><nom_fr>Course</nom_fr></genre>"
			       "<genre><id>3</id><parent>2</parent><nom_en>Grand</nom_en></genre>"
			       "<genre><id>1</id><nom_en>Action2</nom_en></genre>"
			       "<genre><id>4</id><parent>4</parent><nom_en>Self</nom_en></genre>"
			       "<genre><id>5</id><parent>99</parent><nom_en>Missing</nom_en></genre>"
			       "<genre><id>6</id><parent>1</parent><nom_en>Late</nom_en></genre>"
			       "</genres>";
		}
		std::vector<std::array<std::string, 6>> added;
		std::string error;
		EsGenres* parsed = es_genres_open(view(path), &added, [](void* out, const EsGenre* genre)
		    { static_cast<std::vector<std::array<std::string, 6>>*>(out)->push_back({ text(genre->nameEn), text(genre->nameFr), text(genre->nameDe), text(genre->nameEs), text(genre->namePt), text(genre->nameJa) }); }, &error, append);
		CHECK(parsed != nullptr && error.empty(), error);
		if (parsed != nullptr)
		{
			// The links of this file against the map semantics of the old code (last id wins).
			std::vector<genre_old::Node> xmlNodes;
			const int ids[] = { 1, 2, 3, 1, 4, 5, 6 };
			const int parents[] = { 0, 1, 2, 0, 4, 99, 1 };
			genre_old::Model xmlModel;
			for (int i = 0; i < 7; ++i)
			{
				genre_old::Node node;
				node.id = ids[i];
				node.parentId = parents[i];
				xmlModel.nodes.push_back(node);
			}
			xmlModel.link();
			std::vector<GenreLinkRec> expected;
			for (size_t i = 0; i < xmlModel.nodes.size(); ++i)
			{
				const genre_old::Node& node = xmlModel.nodes[i];
				if (node.parent == nullptr)
					continue;
				size_t parent = 0;
				for (size_t j = 0; j < xmlModel.nodes.size(); ++j)
					if (&xmlModel.nodes[j] == node.parent)
						parent = j;
				expected.push_back({ i, parent, node.parent->parentId == 0 });
			}
			std::vector<GenreLinkRec> got;
			es_genres_links(parsed, &got, addGenreLink);
			CHECK(got.size() == expected.size(), "links count");
			for (size_t i = 0; i < std::min(got.size(), expected.size()); ++i)
				CHECK(got[i].child == expected[i].child && got[i].parent == expected[i].parent && got[i].addChild == expected[i].addChild, "link " + std::to_string(i));
			std::vector<GenreLinkRec> none;
			es_genres_links(nullptr, &none, addGenreLink);
			CHECK(none.empty(), "null parsed genres");

			genre_old::Model nameModel;
			for (int id : { 0, 1, 2, 7 })
			{
				nameModel.nodes.push_back(genre_old::Node{ id, 0, {}, nullptr, {} });
				nameModel.map[id] = &nameModel.nodes.back();
			}
			EsGenresHost nameHost = genre_old::host(nameModel);
			for (const std::string& name : { "Action", "action", "COURSE", "Action / Course", "Unknown", "Race / Action", "", "x/y", "  action  " })
			{
				int32_t id = es_genres_find(parsed, view(name));
				auto oldFound = nameModel.map.find(id);
				void* oldPointer = oldFound != nameModel.map.cend() ? oldFound->second : nullptr;
				void* newPointer = es_genre_from_name(parsed, &nameHost, view(name));
				CHECK(newPointer == oldPointer, "from name " + name);
			}
			void* nullParsed = es_genre_from_name(nullptr, &nameHost, view("Action"));
			auto zero = nameModel.map.find(0);
			CHECK(nullParsed == (zero != nameModel.map.cend() ? zero->second : nullptr), "null parsed lookup uses id 0");
		}
		std::remove(path.c_str());

		// Random synthetic genre lists and queries.
		static const char* someNames[] = { "", "Action", "Course", "RPG", "F\xc3\xbatbol", "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e", "A / B", "\xff\xfe", " x " };
		for (int iteration = 0; iteration < 400; ++iteration)
		{
			genre_old::Model model;
			const int count = 1 + static_cast<int>(generator() % 14);
			for (int i = 0; i < count; ++i)
			{
				genre_old::Node node;
				node.id = 1 + static_cast<int>(generator() % 8);
				node.parentId = static_cast<int>(generator() % 11);
				for (int language = 0; language < 6; ++language)
					node.names[language] = (generator() % 4 == 0) ? std::string() : someNames[generator() % (sizeof(someNames) / sizeof(someNames[0]))];
				model.nodes.push_back(node);
			}
			model.link();
			model.language = "de_DE";

			std::vector<std::string> pieces;
			const int pieceCount = static_cast<int>(generator() % 8);
			for (int i = 0; i < pieceCount; ++i)
			{
				switch (generator() % 7)
				{
				case 0:
					pieces.push_back(std::to_string(1 + generator() % 8));
					break;
				case 1:
					pieces.push_back("  " + std::to_string(generator() % 10) + "x");
					break;
				case 2:
					pieces.push_back("");
					break;
				case 3:
					pieces.push_back("-1");
					break;
				case 4:
					pieces.push_back(randomText(1 + generator() % 4, true));
					break;
				case 5:
					pieces.push_back(std::to_string(generator() % 12));
					break;
				default:
					pieces.push_back(" " + std::to_string(1 + generator() % 8));
					break;
				}
			}
			model.gameIds = joinOld(pieces, ",");
			EsGenresHost host = genre_old::host(model);
			const int callsBefore = model.languageCalls;
			const int lookupsBefore = model.lookups;

			std::vector<std::string> gotNames;
			es_genres_filters_names(&host, &model, &gotNames, addText);
			CHECK(gotNames == genre_old::filtersNames(model), "filters names " + std::to_string(iteration));

			const std::vector<std::string> ids = pieces;
			std::vector<EsText> idViews;
			for (const std::string& id : ids)
				idViews.push_back(view(id));
			for (bool localized : { false, true })
			{
				std::string got;
				es_genre_string_from_ids(&host, { idViews.data(), idViews.size() }, localized, &got, append);
				CHECK(got == genre_old::stringFromIds(model, ids, localized, 1), "genre string " + std::to_string(iteration) + (localized ? " localized" : " English"));
			}
			CHECK(model.languageCalls == callsBefore, "language cache not asked again");

			for (int id = -3; id <= 10; ++id)
			{
				int32_t before = model.lookups;
				CHECK(es_genre_exists(&host, id) == genre_old::exists(model, id), "exists " + std::to_string(id));
				if (id <= 0)
					CHECK(model.lookups == before, "no lookup for a non positive id");
				CHECK(es_genre_exists_for_game(&host, &model, id) == genre_old::existsForGame(model, id), "exists for game " + std::to_string(id));
			}
			(void)lookupsBefore;
		}
	}
}   // namespace

// ---------------------------------------------------------------------------
// Folders: FileDataFolder.cpp
// ---------------------------------------------------------------------------
namespace folder_old
{
	struct Index;
	struct System;

	struct Node
	{
		bool isGame = false;
		bool isFolder = false;
		bool hidden = false;
		bool kid = true;
		bool virtualStorage = false;
		std::string name;
		Node* source = nullptr;
		Node* uniqueGame = nullptr;
		size_t childCount = 0;
		System* system = nullptr;
	};

	struct Index
	{
		bool filtered = true;
		bool relevancy = false;
		std::unordered_map<Node*, int> scores;
	};

	struct System
	{
		std::string name;
		std::string viewMode;
		bool gameSystem = true;
		bool collection = false;
		bool groupChild = false;
		std::string showHidden;
		std::string hiddenExtensions;
		bool favoritesFirst = false;
		Index* index = nullptr;
	};

	struct Model
	{
		std::deque<Node> nodes;
		std::deque<System> systems;
		std::deque<Index> indexes;
		Node* root = nullptr;
		std::vector<Node*> items;
		std::unordered_set<Node*> hiddenSources;
		std::unordered_map<Node*, std::vector<Node*>> displayed;
		std::vector<Node*> cursorStack;
		bool showHiddenFiles = false;
		bool forceDisableFilters = false;
		bool showFoldersFirst = false;
		bool kiosk = false;
		bool kid = false;
		bool flatSeen = false;
		bool itemsCalled = false;
		bool hiddenVersionsCalled = false;
		size_t hiddenVersionsCount = 0;
		bool hiddenVersionsCollection = false;
		int itemsCalls = 0;
	};

	void* nodeSystem(void*, void* folder)
	{
		Node* node = static_cast<Node*>(folder);
		return node != nullptr ? node->system : nullptr;
	}

	void* nodeSource(void*, void* file)
	{
		Node* node = static_cast<Node*>(file);
		return node != nullptr ? node->source : nullptr;
	}

	void* viewSystem(void*, void* system)
	{
		return system;
	}

	bool isGame(void*, void* file)
	{
		Node* node = static_cast<Node*>(file);
		return node != nullptr && node->isGame;
	}

	bool isFolder(void*, void* file)
	{
		Node* node = static_cast<Node*>(file);
		return node != nullptr && node->isFolder;
	}

	bool isVirtualStorage(void*, void* folder)
	{
		Node* node = static_cast<Node*>(folder);
		return node != nullptr && node->virtualStorage;
	}

	bool hidden(void*, void* file)
	{
		Node* node = static_cast<Node*>(file);
		return node != nullptr && node->hidden;
	}

	bool kidGame(void*, void* file)
	{
		Node* node = static_cast<Node*>(file);
		return node != nullptr && node->kid;
	}

	size_t childCount(void*, void* folder)
	{
		Node* node = static_cast<Node*>(folder);
		return node != nullptr ? node->childCount : 0;
	}

	void fileName(void*, void* file, void* out, EsAppend add)
	{
		Node* node = static_cast<Node*>(file);
		if (node == nullptr)
			return;
		add(out, reinterpret_cast<const uint8_t*>(node->name.data()), node->name.size());
	}

	void* uniqueGame(void*, void* folder)
	{
		Node* node = static_cast<Node*>(folder);
		return node != nullptr ? node->uniqueGame : nullptr;
	}

	void systemName(void*, void* system, void* out, EsAppend add)
	{
		System* value = static_cast<System*>(system);
		if (value == nullptr)
			return;
		add(out, reinterpret_cast<const uint8_t*>(value->name.data()), value->name.size());
	}

	void folderViewMode(void*, void* system, void* out, EsAppend add)
	{
		System* value = static_cast<System*>(system);
		if (value == nullptr)
			return;
		add(out, reinterpret_cast<const uint8_t*>(value->viewMode.data()), value->viewMode.size());
	}

	bool systemGameSystem(void*, void* system)
	{
		System* value = static_cast<System*>(system);
		return value != nullptr && value->gameSystem;
	}

	bool systemCollection(void*, void* system)
	{
		System* value = static_cast<System*>(system);
		return value != nullptr && value->collection;
	}

	bool systemGroupChild(void*, void* system)
	{
		System* value = static_cast<System*>(system);
		return value != nullptr && value->groupChild;
	}

	void systemShowHidden(void*, void* system, void* out, EsAppend add)
	{
		System* value = static_cast<System*>(system);
		if (value == nullptr)
			return;
		add(out, reinterpret_cast<const uint8_t*>(value->showHidden.data()), value->showHidden.size());
	}

	void systemHiddenExtensions(void*, void* system, void* out, EsAppend add)
	{
		System* value = static_cast<System*>(system);
		if (value == nullptr)
			return;
		add(out, reinterpret_cast<const uint8_t*>(value->hiddenExtensions.data()), value->hiddenExtensions.size());
	}

	bool systemFavoritesFirst(void*, void* system)
	{
		System* value = static_cast<System*>(system);
		return value != nullptr && value->favoritesFirst;
	}

	bool showHiddenFiles(void* context)
	{
		return static_cast<Model*>(context)->showHiddenFiles;
	}

	bool forceDisableFilters(void* context)
	{
		return static_cast<Model*>(context)->forceDisableFilters;
	}

	bool showFoldersFirst(void* context)
	{
		return static_cast<Model*>(context)->showFoldersFirst;
	}

	bool isKiosk(void* context)
	{
		return static_cast<Model*>(context)->kiosk;
	}

	bool isKid(void* context)
	{
		return static_cast<Model*>(context)->kid;
	}

	void items(void* context, void*, bool flat, void* view, void* out, void (*add)(void* out, void* file))
	{
		Model* model = static_cast<Model*>(context);
		model->itemsCalled = true;
		model->flatSeen = flat;
		model->itemsCalls++;
		(void)view;
		for (Node* item : model->items)
			add(out, item);
	}

	void hiddenVersions(void* context, const void* const* itemsList, size_t count, bool isCollection, uint8_t* hiddenFlags)
	{
		Model* model = static_cast<Model*>(context);
		model->hiddenVersionsCalled = true;
		model->hiddenVersionsCount = count;
		model->hiddenVersionsCollection = isCollection;
		for (size_t i = 0; i < count; ++i)
		{
			Node* item = static_cast<Node*>(const_cast<void*>(itemsList[i]));
			hiddenFlags[i] = item != nullptr && item->source != nullptr && model->hiddenSources.count(item->source) > 0 ? 1 : 0;
		}
	}

	void* systemIndex(void*, void* system)
	{
		System* value = static_cast<System*>(system);
		return value != nullptr ? value->index : nullptr;
	}

	bool indexFiltered(void*, void* index)
	{
		Index* value = static_cast<Index*>(index);
		return value != nullptr && value->filtered;
	}

	int32_t indexScore(void*, void* index, void* file)
	{
		Index* value = static_cast<Index*>(index);
		Node* node = static_cast<Node*>(file);
		if (value == nullptr || node == nullptr)
			return 0;
		auto found = value->scores.find(node);
		return found != value->scores.cend() ? found->second : 0;
	}

	bool indexRelevancy(void*, void* index)
	{
		Index* value = static_cast<Index*>(index);
		return value != nullptr && value->relevancy;
	}

	void displayedChildren(void* context, void* folder, void* out, void (*add)(void* out, void* file))
	{
		Model* model = static_cast<Model*>(context);
		Node* node = static_cast<Node*>(folder);
		if (node == nullptr)
			return;
		auto found = model->displayed.find(node);
		if (found == model->displayed.cend())
			return;
		for (Node* item : found->second)
			add(out, item);
	}

	void stackPush(void* context, void* folder)
	{
		static_cast<Model*>(context)->cursorStack.push_back(static_cast<Node*>(folder));
	}

	void stackPop(void* context)
	{
		Model* model = static_cast<Model*>(context);
		if (!model->cursorStack.empty())
			model->cursorStack.pop_back();
	}

	bool stackEmpty(void* context)
	{
		return static_cast<Model*>(context)->cursorStack.empty();
	}

	EsFolderDisplayHost host(Model& model)
	{
		return { &model, nodeSystem, nodeSource, viewSystem, isGame, isFolder, isVirtualStorage, hidden, kidGame, childCount, fileName, uniqueGame,
			systemName, folderViewMode, systemGameSystem, systemCollection, systemGroupChild, systemShowHidden, systemHiddenExtensions,
			systemFavoritesFirst, showHiddenFiles, forceDisableFilters, showFoldersFirst, isKiosk, isKid, items, hiddenVersions,
			systemIndex, indexFiltered, indexScore, indexRelevancy, displayedChildren, stackPush, stackPop, stackEmpty };
	}

	std::string lowerAscii(std::string value)
	{
		for (char& c : value)
			if (c >= 'A' && c <= 'Z')
				c = static_cast<char>(c - 'A' + 'a');
		return value;
	}

	std::string extensionOf(const std::string& name)
	{
		const size_t dot = name.rfind('.');
		return dot == std::string::npos ? std::string() : name.substr(dot + 1);
	}

	struct Result
	{
		std::vector<Node*> items;
		std::vector<std::pair<Node*, int>> scores;
		bool useScores = false;
		bool foldersFirst = false;
		bool favoritesFirst = false;
	};

	Result display(Model& model)
	{
		Result result;
		Node* root = model.root;
		System* system = root->system;
		const std::string mode = system->viewMode;
		const bool gameSystem = system->gameSystem;
		const bool collection = system->collection;
		std::string hiddenSetting = (gameSystem && !collection) ? system->hiddenExtensions : std::string();

		bool showHidden = system->showHidden == "1" ? true : system->showHidden == "0" ? false
		                                                                               : model.showHiddenFiles;
		if (!model.forceDisableFilters && model.kiosk)
			showHidden = false;
		const bool filterKid = !model.forceDisableFilters && model.kid;
		std::vector<std::string> hiddenExtensions;
		if (gameSystem && !collection)
		{
			std::string lowered = lowerAscii(hiddenSetting);
			if (!lowered.empty())
				for (const std::string& part : splitText(lowered, ';', false))
					hiddenExtensions.push_back(part);
		}

		auto hidesView = [&](bool isHidden, bool kidFlag, bool isGame, const std::string& name)
		{
			if (!showHidden && isHidden)
				return true;
			if (filterKid && isGame && !kidFlag)
				return true;
			if (isGame)
			{
				const std::string extension = lowerAscii(extensionOf(name));
				for (const std::string& hiddenExtension : hiddenExtensions)
					if (hiddenExtension == extension)
						return true;
			}
			return false;
		};

		Index* index = system->index;
		if (index != nullptr && !index->filtered)
			index = nullptr;

		const bool flat = mode == "never";
		(void)flat;
		model.itemsCalled = true;
		const std::vector<Node*>& items = model.items;
		const bool refactor = mode == "having multiple games";

		for (Node* item : items)
		{
			const bool isGameItem = item->isGame;
			if (hidesView(item->hidden, isGameItem && item->kid, isGameItem, item->name))
				continue;
			if (isGameItem && item->source != nullptr && model.hiddenSources.count(item->source) > 0)
				continue;
			if (index != nullptr)
			{
				auto found = index->scores.find(item);
				const int score = found != index->scores.cend() ? found->second : 0;
				if (score == 0)
					continue;
				result.scores.push_back({ item, score });
			}
			if (item->isFolder && refactor)
			{
				if (item->childCount == 0)
					continue;
				if (item->virtualStorage && item->source != nullptr && item->source->system != nullptr && item->source->system->groupChild && item->source->system->name == "windows_installers")
				{
					result.items.push_back(item);
					continue;
				}
				Node* unique = item->uniqueGame;
				if (unique != nullptr)
				{
					if (index != nullptr)
					{
						auto found = index->scores.find(unique);
						const int score = found != index->scores.cend() ? found->second : 0;
						if (score == 0)
							continue;
					}
					if (hidesView(unique->hidden, unique->kid, true, unique->name))
						continue;
					result.items.push_back(unique);
					continue;
				}
			}
			result.items.push_back(item);
		}

		if (index != nullptr && index->relevancy)
			result.useScores = true;
		else
		{
			result.useScores = false;
			result.foldersFirst = model.showFoldersFirst;
			result.favoritesFirst = system->favoritesFirst;
		}
		return result;
	}

	std::optional<std::vector<Node*>> cursor(Model& model, Node* folder, Node* toFind, std::vector<Node*>& stack)
	{
		std::vector<Node*> list;
		auto found = model.displayed.find(folder);
		if (found != model.displayed.cend())
			list = found->second;

		if (std::find(list.cbegin(), list.cend(), toFind) != list.cend())
			return list;

		for (Node* item : list)
		{
			if (!item->isFolder)
				continue;
			stack.push_back(item);
			auto result = cursor(model, item, toFind, stack);
			if (result.has_value())
				return result;
			stack.pop_back();
		}

		if (stack.empty())
			return list;
		return std::nullopt;
	}

	void addNodeIndex(void* out, void* file)
	{
		// The test passes the vector of Node* and keeps the pointers.
		static_cast<std::vector<Node*>*>(out)->push_back(static_cast<Node*>(file));
	}

	void addScoreEntry(void* out, void* file, int32_t score)
	{
		static_cast<std::vector<std::pair<Node*, int>>*>(out)->push_back({ static_cast<Node*>(file), score });
	}
}   // namespace folder_old

namespace
{
	std::vector<std::string> folderNames()
	{
		return { "Game.bin", "Game.ZIP", "Other.zip", "NoExt", "Folder", "Folder.ZIP", " game.SFC ", std::string("\xff\xfe.zip") };
	}

	void testFolders()
	{
		for (int iteration = 0; iteration < 500; ++iteration)
		{
			folder_old::Model model;
			model.systems.resize(2);
			model.indexes.resize(1);
			model.systems[0].name = (generator() % 5 == 0) ? "windows_installers" : "nes";
			const char* modes[] = { "never", "having multiple games", "always", "" };
			model.systems[0].viewMode = modes[generator() % 4];
			model.systems[0].gameSystem = generator() % 5 != 0;
			model.systems[0].collection = generator() % 4 == 0;
			model.systems[0].groupChild = generator() % 2 == 0;
			model.systems[0].showHidden = (generator() % 3 == 0) ? "1" : (generator() % 3 == 0 ? "0" : "");
			const char* hiddenExts[] = { "", "zip", "ZIP;iso", "bin", "zip;;bin", "s fc" };
			model.systems[0].hiddenExtensions = hiddenExts[generator() % 6];
			model.systems[0].favoritesFirst = generator() % 2 == 0;
			model.systems[0].index = generator() % 4 == 0 ? nullptr : &model.indexes[0];
			model.indexes[0].filtered = generator() % 3 != 0;
			model.indexes[0].relevancy = generator() % 2 == 0;

			model.systems[1].name = "windows_installers";
			model.systems[1].groupChild = true;
			model.systems[1].gameSystem = true;

			model.showHiddenFiles = generator() % 2 == 0;
			model.forceDisableFilters = generator() % 4 == 0;
			model.showFoldersFirst = generator() % 2 == 0;
			model.kiosk = generator() % 3 == 0;
			model.kid = generator() % 2 == 0;

			const int nodeCount = 2 + static_cast<int>(generator() % 14);
			for (int i = 0; i < nodeCount; ++i)
			{
				folder_old::Node node;
				const int kind = static_cast<int>(generator() % 6);
				node.isFolder = kind == 0 || kind == 1;
				node.isGame = !node.isFolder;
				node.hidden = generator() % 4 == 0;
				node.kid = generator() % 3 != 0;
				node.virtualStorage = node.isFolder && generator() % 2 == 0;
				const std::vector<std::string> names = folderNames();
				node.name = names[generator() % names.size()];
				node.system = &model.systems[generator() % 2];
				node.childCount = generator() % 3 == 0 ? 0 : generator() % 4;
				model.nodes.push_back(node);
			}
			model.root = &model.nodes[0];
			model.nodes[0].isFolder = true;
			model.nodes[0].isGame = false;
			model.nodes[0].system = &model.systems[0];
			for (folder_old::Node& node : model.nodes)
			{
				if (node.source == nullptr && generator() % 2 == 0)
					node.source = &model.nodes[generator() % model.nodes.size()];
				if (node.isFolder && node.uniqueGame == nullptr && generator() % 2 == 0)
					node.uniqueGame = &model.nodes[generator() % model.nodes.size()];
			}
			for (int i = 1; i < nodeCount; ++i)
				model.items.push_back(&model.nodes[i]);
			// The old code can follow a null source when a virtual folder is on windows_installers; keep the model
			// in its defined domain by giving every virtual folder a source when its system can match.
			for (folder_old::Node& node : model.nodes)
				if (node.virtualStorage && node.source == nullptr)
					node.source = &model.nodes[generator() % model.nodes.size()];

			for (int i = 0; i < 4; ++i)
				if (generator() % 2 == 0)
					model.hiddenSources.insert(&model.nodes[generator() % model.nodes.size()]);
			for (folder_old::Node& node : model.nodes)
				if (generator() % 3 == 0)
					model.indexes[0].scores[&node] = static_cast<int>(generator() % 5) - 1;

			const folder_old::Result expected = folder_old::display(model);
			EsFolderDisplayHost host = folder_old::host(model);
			std::vector<folder_old::Node*> gotItems;
			std::vector<std::pair<folder_old::Node*, int>> gotScores;
			EsFolderDisplayRules rules = {};
			es_folder_display_list(&host, model.root, &gotItems, folder_old::addNodeIndex, &gotScores, folder_old::addScoreEntry, &rules);
			const std::string label = "folder " + std::to_string(iteration);
			CHECK(gotItems == expected.items, label + " items");
			CHECK(gotScores == expected.scores, label + " scores");
			CHECK(rules.useScores == expected.useScores, label + " useScores");
			CHECK(rules.foldersFirst == expected.foldersFirst, label + " foldersFirst");
			CHECK(rules.favoritesFirst == expected.favoritesFirst, label + " favoritesFirst");
			CHECK(model.itemsCalled && model.itemsCalls == 1, label + " items called once");
			CHECK(model.flatSeen == (model.systems[0].viewMode == "never"), label + " flat mode");
			CHECK(model.hiddenVersionsCalled && model.hiddenVersionsCount == model.items.size(), label + " hidden versions");
			CHECK(model.hiddenVersionsCollection == model.systems[0].collection, label + " hidden collection");
		}

		// Missing system or bounds do not fail.
		{
			folder_old::Model model;
			model.nodes.resize(1);
			model.root = &model.nodes[0];
			model.nodes[0].system = nullptr;
			EsFolderDisplayHost host = folder_old::host(model);
			std::vector<folder_old::Node*> items;
			std::vector<std::pair<folder_old::Node*, int>> scores;
			EsFolderDisplayRules rules = {};
			es_folder_display_list(&host, model.root, &items, folder_old::addNodeIndex, &scores, folder_old::addScoreEntry, &rules);
			CHECK(items.empty() && scores.empty() && !rules.useScores && !rules.foldersFirst && !rules.favoritesFirst, "missing folder system");
			es_folder_display_list(&host, nullptr, &items, folder_old::addNodeIndex, &scores, folder_old::addScoreEntry, &rules);
			CHECK(items.empty() && scores.empty(), "null folder");
		}

		// Cursor walks, stacks and the result of the old recursion.
		for (int iteration = 0; iteration < 400; ++iteration)
		{
			folder_old::Model model;
			const int count = 2 + static_cast<int>(generator() % 12);
			model.nodes.resize(count);
			for (int i = 0; i < count; ++i)
			{
				model.nodes[i].isFolder = generator() % 2 == 0;
				model.nodes[i].isGame = !model.nodes[i].isFolder;
				model.nodes[i].name = randomText(1 + generator() % 5, true);
			}
			// Acyclic edges from lower to higher indexes.
			for (int i = 0; i < count; ++i)
				for (int j = i + 1; j < count; ++j)
					if (generator() % 3 == 0)
						model.displayed[&model.nodes[i]].push_back(&model.nodes[j]);
			folder_old::Node* root = &model.nodes[0];
			folder_old::Node* target = &model.nodes[generator() % count];
			if (generator() % 5 == 0)
				target = nullptr;
			if (generator() % 4 == 0 && count > 1)
				model.cursorStack.push_back(&model.nodes[generator() % count]);
			std::vector<folder_old::Node*> oldStack = model.cursorStack;
			const std::optional<std::vector<folder_old::Node*>> expected = folder_old::cursor(model, root, target, oldStack);

			EsFolderDisplayHost host = folder_old::host(model);
			std::vector<folder_old::Node*> got;
			const bool hasResult = es_folder_find_at_cursor(&host, root, target, &got, folder_old::addNodeIndex);
			const std::string label = "cursor " + std::to_string(iteration);
			CHECK(hasResult == expected.has_value(), label + " has result");
			if (expected.has_value())
				CHECK(got == *expected, label + " result");
			else
				CHECK(got.empty(), label + " no result items");
			CHECK(model.cursorStack == oldStack, label + " stack");
		}
	}
}   // namespace

// ---------------------------------------------------------------------------
// Save states: SaveState.cpp
// ---------------------------------------------------------------------------
namespace save_old
{
	struct Config
	{
		bool incremental = false;
		bool active = false;
		std::string emulator;
		std::string core;
	};

	struct State
	{
		std::optional<Config> config;
		int slot = -99;
		bool racommands = false;
		std::string fileName;
		std::string screenshot;
		std::string fileGenerator;
		std::string imageGenerator;
		std::string autoFileBackup;
		std::string autoImageBackup;
		std::string newSlotFile;
		std::string newSlotChecksum;
	};

	struct Game
	{
		bool repositoryIncremental = false;
		std::string emulator;
		std::string core;
	};

	struct Model
	{
		State state;
		Game game;
		std::unordered_map<std::string, std::string> files;
		std::unordered_set<std::string> failCopyTo;
		std::vector<std::string> ops;
		int32_t nextFreeSlot = -99;
		bool increments = true;
		bool usesCurrentSlot = false;
		bool renumber = false;
	};

	void op(Model& model, const std::string& line)
	{
		model.ops.push_back(line);
	}

	std::string filename(const State& state, int slot, bool fullPath, bool image)
	{
		// The generator pattern is encoded so that the parameters passed by Rust are visible.
		return (image ? "I" : "S") + std::string(fullPath ? "F" : "R") + ":" + (image ? state.imageGenerator : state.fileGenerator) + ":" + std::to_string(slot);
	}

	bool exists(Model& model, const std::string& path)
	{
		op(model, "exists:" + path);
		return model.files.find(path) != model.files.cend();
	}

	void removeFile(Model& model, const std::string& path)
	{
		op(model, "remove:" + path);
		model.files.erase(path);
	}

	void renameFile(Model& model, const std::string& from, const std::string& to)
	{
		op(model, "rename:" + from + ":" + to);
		auto found = model.files.find(from);
		if (found != model.files.cend())
		{
			const std::string content = found->second;
			model.files.erase(found);
			model.files[to] = content;
		}
	}

	bool copyFile(Model& model, const std::string& from, const std::string& to)
	{
		op(model, "copy:" + from + ":" + to);
		if (model.failCopyTo.count(to) > 0)
			return false;
		auto found = model.files.find(from);
		if (found == model.files.cend())
			return false;
		model.files[to] = found->second;
		return true;
	}

	std::string md5(Model& model, const std::string& path)
	{
		op(model, "md5:" + path);
		auto found = model.files.find(path);
		return found != model.files.cend() ? found->second : std::string();
	}

	// The old SaveState::setupSaveState.
	std::string setup(Model& model, Game* game, const std::string& command)
	{
		if (game == nullptr)
			return command;
		State& state = model.state;
		const bool supportsIncremental = state.config.has_value() ? state.config->incremental : game->repositoryIncremental;
		op(model, "next_slot");
		const int nextSlot = model.nextFreeSlot;

		EsStateStart start = {};
		start.file = view(state.fileName);
		start.slot = state.slot;
		start.nextSlot = nextSlot;
		start.isRetroArch = state.racommands;
		start.canIncrement = supportsIncremental;
		start.increments = model.increments;
		start.usesCurrentSlot = model.usesCurrentSlot;

		if (state.slot >= -1 && state.config.has_value() && !state.config->active && !state.racommands)
		{
			start.changesEmulator = true;
			start.emulator = view(state.config->emulator);
			start.core = view(state.config->core);
		}

		std::string cmd;
		es_state_command(view(command), &start, &cmd, append);

		const bool incrementalSaveStates = start.increments && supportsIncremental;

		if (state.slot != -1 && state.slot != -99 && state.racommands)
		{
			const std::string autoFilename = filename(state, -1, true, false);
			if (exists(model, autoFilename))
			{
				removeFile(model, autoFilename + ".bak");
				renameFile(model, autoFilename, autoFilename + ".bak");
			}

			const std::string autoImage = autoFilename + ".png";
			if (exists(model, autoImage))
			{
				removeFile(model, autoImage + ".bak");
				renameFile(model, autoImage, autoImage + ".bak");
			}

			state.autoImageBackup = autoImage;
			state.autoFileBackup = autoFilename;

			if (!state.fileName.empty())
			{
				copyFile(model, state.fileName, autoFilename);
				if (incrementalSaveStates && nextSlot >= 0 && static_cast<int64_t>(state.slot) + 1 != nextSlot)
				{
					state.newSlotFile = filename(state, nextSlot, true, false);
					removeFile(model, state.newSlotFile);
					if (copyFile(model, state.fileName, state.newSlotFile))
						state.newSlotChecksum = md5(model, state.fileName);
				}
			}
		}

		return cmd;
	}

	// The old SaveState::onGameEnded.
	void ended(Model& model, Game* game)
	{
		State& state = model.state;
		if (state.racommands)
		{
			if (state.slot < 0)
				return;

			if (!state.newSlotChecksum.empty() && exists(model, state.newSlotFile))
			{
				const std::string fileChecksum = md5(model, state.newSlotFile);
				if (fileChecksum == state.newSlotChecksum)
					removeFile(model, state.newSlotFile);
			}

			if (!state.autoFileBackup.empty())
			{
				removeFile(model, state.autoFileBackup);
				renameFile(model, state.autoFileBackup + ".bak", state.autoFileBackup);
			}

			if (!state.autoImageBackup.empty())
			{
				removeFile(model, state.autoImageBackup);
				renameFile(model, state.autoImageBackup + ".bak", state.autoImageBackup);
			}
		}

		if (state.config.has_value() && state.config->incremental && game != nullptr)
		{
			op(model, "renumber");
			model.renumber = true;
		}
	}

	// The old SaveState::copyToSlot.
	bool copyToSlot(Model& model, int slot, bool move)
	{
		State& state = model.state;
		if (slot < 0)
			return false;
		if (!exists(model, state.fileName))
			return false;

		const std::string destState = filename(state, slot, true, false);
		const std::string destStateImage = filename(state, slot, true, true);

		if (move)
		{
			renameFile(model, state.fileName, destState);
			if (!state.screenshot.empty())
				renameFile(model, state.screenshot, destStateImage);
		}
		else
		{
			copyFile(model, state.fileName, destState);
			if (!state.screenshot.empty())
				copyFile(model, state.screenshot, destStateImage);
		}

		return true;
	}

	// Host callbacks of the Rust FFI.
	void appendString(const std::string& value, void* out, EsAppend add)
	{
		add(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}

	bool hasConfig(void* context, void* state)
	{
		return static_cast<State*>(state) != nullptr && static_cast<State*>(state)->config.has_value();
	}

	bool configIncremental(void*, void* state)
	{
		State* found = static_cast<State*>(state);
		return found != nullptr && found->config.has_value() && found->config->incremental;
	}

	bool configIsActive(void*, void* state, void* game)
	{
		State* found = static_cast<State*>(state);
		return found != nullptr && found->config.has_value() && found->config->active && game != nullptr;
	}

	void configEmulator(void*, void* state, void* out, EsAppend add)
	{
		State* found = static_cast<State*>(state);
		if (found != nullptr && found->config.has_value())
			appendString(found->config->emulator, out, add);
	}

	void configCore(void*, void* state, void* out, EsAppend add)
	{
		State* found = static_cast<State*>(state);
		if (found != nullptr && found->config.has_value())
			appendString(found->config->core, out, add);
	}

	int32_t slot(void*, void* state)
	{
		State* found = static_cast<State*>(state);
		return found != nullptr ? found->slot : -99;
	}

	bool raCommands(void*, void* state)
	{
		State* found = static_cast<State*>(state);
		return found != nullptr && found->racommands;
	}

	void fileName(void*, void* state, void* out, EsAppend add)
	{
		State* found = static_cast<State*>(state);
		if (found != nullptr)
			appendString(found->fileName, out, add);
	}

	void screenshot(void*, void* state, void* out, EsAppend add)
	{
		State* found = static_cast<State*>(state);
		if (found != nullptr)
			appendString(found->screenshot, out, add);
	}

	void newSlotFile(void*, void* state, void* out, EsAppend add)
	{
		State* found = static_cast<State*>(state);
		if (found != nullptr)
			appendString(found->newSlotFile, out, add);
	}

	void newSlotChecksum(void*, void* state, void* out, EsAppend add)
	{
		State* found = static_cast<State*>(state);
		if (found != nullptr)
			appendString(found->newSlotChecksum, out, add);
	}

	void autoFileBackup(void*, void* state, void* out, EsAppend add)
	{
		State* found = static_cast<State*>(state);
		if (found != nullptr)
			appendString(found->autoFileBackup, out, add);
	}

	void autoImageBackup(void*, void* state, void* out, EsAppend add)
	{
		State* found = static_cast<State*>(state);
		if (found != nullptr)
			appendString(found->autoImageBackup, out, add);
	}

	void setNewSlotFile(void*, void* state, EsText path)
	{
		State* found = static_cast<State*>(state);
		if (found != nullptr)
			found->newSlotFile = text(path);
	}

	void setNewSlotChecksum(void*, void* state, EsText checksum)
	{
		State* found = static_cast<State*>(state);
		if (found != nullptr)
			found->newSlotChecksum = text(checksum);
	}

	void setAutoFileBackup(void*, void* state, EsText path)
	{
		State* found = static_cast<State*>(state);
		if (found != nullptr)
			found->autoFileBackup = text(path);
	}

	void setAutoImageBackup(void*, void* state, EsText path)
	{
		State* found = static_cast<State*>(state);
		if (found != nullptr)
			found->autoImageBackup = text(path);
	}

	bool repositorySupportsIncremental(void*, void* game)
	{
		Game* found = static_cast<Game*>(game);
		return found != nullptr && found->repositoryIncremental;
	}

	int32_t nextFreeSlot(void* context, void*, void* game)
	{
		if (game == nullptr)
			return -99;
		Model* model = static_cast<Model*>(context);
		op(*model, "next_slot");
		return model->nextFreeSlot;
	}

	bool increments(void* context)
	{
		return static_cast<Model*>(context)->increments;
	}

	bool usesCurrentSlot(void* context)
	{
		return static_cast<Model*>(context)->usesCurrentSlot;
	}

	void renumberSlots(void* context, void* game, void*)
	{
		if (game == nullptr)
			return;
		Model* model = static_cast<Model*>(context);
		op(*model, "renumber");
		model->renumber = true;
	}

	void stateFilename(void*, void* state, int32_t slotValue, bool fullPath, bool image, void* out, EsAppend add)
	{
		State* found = static_cast<State*>(state);
		if (found != nullptr)
			appendString(filename(*found, slotValue, fullPath, image), out, add);
	}

	bool exists(void* context, EsText path)
	{
		return exists(*static_cast<Model*>(context), text(path));
	}

	void removeFile(void* context, EsText path)
	{
		removeFile(*static_cast<Model*>(context), text(path));
	}

	void renameFile(void* context, EsText from, EsText to)
	{
		renameFile(*static_cast<Model*>(context), text(from), text(to));
	}

	bool copyFile(void* context, EsText from, EsText to)
	{
		return copyFile(*static_cast<Model*>(context), text(from), text(to));
	}

	void md5(void* context, EsText path, void* out, EsAppend add)
	{
		appendString(md5(*static_cast<Model*>(context), text(path)), out, add);
	}

	EsSaveStateHost host(Model& model)
	{
		return { &model, hasConfig, configIncremental, configIsActive, configEmulator, configCore, slot, raCommands, fileName, screenshot,
			newSlotFile, newSlotChecksum, autoFileBackup, autoImageBackup, setNewSlotFile, setNewSlotChecksum, setAutoFileBackup,
			setAutoImageBackup, repositorySupportsIncremental, nextFreeSlot, increments, usesCurrentSlot, renumberSlots, stateFilename,
			exists, removeFile, renameFile, copyFile, md5 };
	}

	bool sameFiles(const Model& a, const Model& b)
	{
		return a.files == b.files;
	}

	bool sameState(const State& a, const State& b)
	{
		return a.config.has_value() == b.config.has_value() &&
		    (!a.config.has_value() || (a.config->incremental == b.config->incremental && a.config->active == b.config->active && a.config->emulator == b.config->emulator && a.config->core == b.config->core)) &&
		    a.slot == b.slot && a.racommands == b.racommands && a.fileName == b.fileName && a.screenshot == b.screenshot &&
		    a.fileGenerator == b.fileGenerator && a.imageGenerator == b.imageGenerator && a.autoFileBackup == b.autoFileBackup &&
		    a.autoImageBackup == b.autoImageBackup && a.newSlotFile == b.newSlotFile && a.newSlotChecksum == b.newSlotChecksum;
	}
}   // namespace save_old

namespace
{
	std::string randomFilePart()
	{
		const char* options[] = { "state/path", "a b.state", "g\xc3\xa9n\xc3\xa9", "\xff\xfe", "x", "" };
		return options[generator() % 6];
	}

	void fillRandomSaveModel(save_old::Model& model)
	{
		auto& state = model.state;
		state.config = (generator() % 4 != 0) ? std::optional<save_old::Config>(save_old::Config{ generator() % 2 == 0, generator() % 2 == 0, randomFilePart() + "emu", randomFilePart() + "core" }) : std::nullopt;
		const int slots[] = { -99, -2, -1, 0, 1, 2, 3, 5, 7 };
		state.slot = slots[generator() % (sizeof(slots) / sizeof(slots[0]))];
		state.racommands = generator() % 2 == 0;
		state.fileName = randomFilePart();
		state.screenshot = randomFilePart();
		state.fileGenerator = randomFilePart() + ".state{{slot}}";
		state.imageGenerator = randomFilePart() + ".png{{slot}}";
		state.autoFileBackup = randomFilePart();
		state.autoImageBackup = randomFilePart();
		state.newSlotFile = randomFilePart();
		state.newSlotChecksum = randomFilePart();
		model.game.repositoryIncremental = generator() % 2 == 0;
		model.game.emulator = randomFilePart();
		model.game.core = randomFilePart();
		model.nextFreeSlot = slots[generator() % (sizeof(slots) / sizeof(slots[0]))];
		model.increments = generator() % 2 == 0;
		model.usesCurrentSlot = generator() % 2 == 0;

		std::vector<std::string> paths = {
			state.fileName,
			state.screenshot,
			state.autoFileBackup,
			state.autoImageBackup,
			state.newSlotFile,
			state.autoFileBackup + ".bak",
			state.autoImageBackup + ".bak",
			state.fileName + ".bak",
		};
		paths.push_back(save_old::filename(state, -1, true, false));
		paths.push_back(save_old::filename(state, -1, true, false) + ".bak");
		paths.push_back(save_old::filename(state, -1, true, false) + ".png");
		paths.push_back(save_old::filename(state, -1, true, false) + ".png.bak");
		for (int slot : slots)
		{
			paths.push_back(save_old::filename(state, slot, true, false));
			paths.push_back(save_old::filename(state, slot, true, true));
		}
		for (const std::string& path : paths)
			if (!path.empty() && generator() % 3 == 0)
				model.files[path] = randomText(1 + generator() % 8, true);
		for (const std::string& path : paths)
			if (generator() % 9 == 0)
				model.failCopyTo.insert(path);
	}

	void testSaveStates()
	{
		// A null game returns the command unchanged, byte for byte.
		{
			save_old::Model model;
			fillRandomSaveModel(model);
			const std::string command = std::string("run\0\xff -rom x", 13);
			EsSaveStateHost host = save_old::host(model);
			std::string got;
			es_save_state_setup(&host, &model.state, nullptr, view(command), &got, append);
			CHECK(got == command, "null game command");
			CHECK(model.ops.empty(), "null game no callbacks");
		}

		// The old and the new decisions on the same random states, files and settings.
		for (int iteration = 0; iteration < 500; ++iteration)
		{
			save_old::Model reference;
			fillRandomSaveModel(reference);
			save_old::Model rust = reference;
			const std::string command = randomText(static_cast<int>(generator() % 25), true) + " -emulator old -core oldcore -rom x";
			const std::string expectedCommand = save_old::setup(reference, &reference.game, command);
			EsSaveStateHost host = save_old::host(rust);
			std::string gotCommand;
			es_save_state_setup(&host, &rust.state, &rust.game, view(command), &gotCommand, append);
			const std::string label = "setup " + std::to_string(iteration);
			CHECK(gotCommand == expectedCommand, label + " command");
			CHECK(save_old::sameState(reference.state, rust.state), label + " state");
			CHECK(save_old::sameFiles(reference, rust), label + " files");
			CHECK(reference.ops == rust.ops, label + " ops");

			// onGameEnded
			save_old::Model refEnded = reference;
			save_old::Model rustEnded = rust;
			save_old::ended(refEnded, &refEnded.game);
			host = save_old::host(rustEnded);
			es_save_state_ended(&host, &rustEnded.state, &rustEnded.game);
			CHECK(save_old::sameState(refEnded.state, rustEnded.state), label + " ended state");
			CHECK(save_old::sameFiles(refEnded, rustEnded), label + " ended files");
			CHECK(refEnded.ops == rustEnded.ops, label + " ended ops");

			// copyToSlot
			const int copySlots[] = { -3, -1, 0, 1, 2, 7 };
			for (int slot : copySlots)
			{
				for (bool move : { false, true })
				{
					save_old::Model refCopy = reference;
					save_old::Model rustCopy = reference;
					const bool expected = save_old::copyToSlot(refCopy, slot, move);
					host = save_old::host(rustCopy);
					const bool got = es_save_state_copy_to_slot(&host, &rustCopy.state, slot, move);
					CHECK(got == expected, label + " copy answer");
					CHECK(save_old::sameFiles(refCopy, rustCopy), label + " copy files");
					CHECK(refCopy.ops == rustCopy.ops, label + " copy ops");
				}
			}
		}
	}
}   // namespace

int main()
{
	testGenres();
	testFolders();
	testSaveStates();

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
