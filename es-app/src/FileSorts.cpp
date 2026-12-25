// The orders that the lists of games can have, with their names in the menus. The sort itself is in Rust:
// rust/es-utils/src/game_order.rs
#include "FileSorts.h"

#include "LocaleES.h"
#include "Settings.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <utility>

namespace FileSorts
{
	static Singleton* sInstance = nullptr;

	Singleton* getInstance()
	{
		if (sInstance == nullptr)
			sInstance = new Singleton();

		return sInstance;
	}

	void reset()
	{
		if (sInstance != nullptr)
			delete sInstance;

		sInstance = nullptr;
	}

	const std::vector<SortType>& getSortTypes()
	{
		return getInstance()->mSortTypes;
	}

	SortType getSortType(int sortId)
	{
		for (auto sort : getSortTypes())
			if (sort.id == sortId)
				return sort;

		return getSortTypes().at(0);
	}

	Singleton::Singleton()
	{
		mSortTypes.push_back(SortType(FILENAME_ASCENDING, true, _("FILENAME, ASCENDING"), _U("\uF15d ")));
		mSortTypes.push_back(SortType(FILENAME_DESCENDING, false, _("FILENAME, DESCENDING"), _U("\uF15e ")));
		mSortTypes.push_back(SortType(RATING_ASCENDING, true, _("RATING, ASCENDING"), _U("\uF165 ")));
		mSortTypes.push_back(SortType(RATING_DESCENDING, false, _("RATING, DESCENDING"), _U("\uF164 ")));
		mSortTypes.push_back(SortType(TIMESPLAYED_ASCENDING, true, _("TIMES PLAYED, ASCENDING"), _U("\uF160 ")));
		mSortTypes.push_back(SortType(TIMESPLAYED_DESCENDING, false, _("TIMES PLAYED, DESCENDING"), _U("\uF161 ")));
		mSortTypes.push_back(SortType(LASTPLAYED_ASCENDING, true, _("LAST PLAYED, ASCENDING"), _U("\uF160 ")));
		mSortTypes.push_back(SortType(LASTPLAYED_DESCENDING, false, _("LAST PLAYED, DESCENDING"), _U("\uF161 ")));
		mSortTypes.push_back(SortType(NUMBERPLAYERS_ASCENDING, true, _("NUMBER PLAYERS, ASCENDING"), _U("\uF162 ")));
		mSortTypes.push_back(SortType(NUMBERPLAYERS_DESCENDING, false, _("NUMBER PLAYERS, DESCENDING"), _U("\uF163 ")));
		mSortTypes.push_back(SortType(RELEASEDATE_ASCENDING, true, _("RELEASE DATE, ASCENDING"), _U("\uF160 ")));
		mSortTypes.push_back(SortType(RELEASEDATE_DESCENDING, false, _("RELEASE DATE, DESCENDING"), _U("\uF161 ")));
		mSortTypes.push_back(SortType(GENRE_ASCENDING, true, _("GENRE, ASCENDING"), _U("\uF15d ")));
		mSortTypes.push_back(SortType(GENRE_DESCENDING, false, _("GENRE, DESCENDING"), _U("\uF15e ")));
		mSortTypes.push_back(SortType(DEVELOPER_ASCENDING, true, _("DEVELOPER, ASCENDING"), _U("\uF15d ")));
		mSortTypes.push_back(SortType(DEVELOPER_DESCENDING, false, _("DEVELOPER, DESCENDING"), _U("\uF15e ")));
		mSortTypes.push_back(SortType(PUBLISHER_ASCENDING, true, _("PUBLISHER, ASCENDING"), _U("\uF15d ")));
		mSortTypes.push_back(SortType(PUBLISHER_DESCENDING, false, _("PUBLISHER, DESCENDING"), _U("\uF15e ")));
		mSortTypes.push_back(SortType(SYSTEM_ASCENDING, true, _("SYSTEM, ASCENDING"), _U("\uF15d ")));
		mSortTypes.push_back(SortType(SYSTEM_DESCENDING, false, _("SYSTEM, DESCENDING"), _U("\uF15e ")));
		mSortTypes.push_back(SortType(FILECREATION_DATE_ASCENDING, true, _("FILE CREATION DATE, ASCENDING"), _U("\uF160 ")));
		mSortTypes.push_back(SortType(FILECREATION_DATE_DESCENDING, false, _("FILE CREATION DATE, DESCENDING"), _U("\uF161 ")));
		mSortTypes.push_back(SortType(GAMETIME_ASCENDING, true, _("GAME TIME, ASCENDING"), _U("\uF160 ")));
		mSortTypes.push_back(SortType(GAMETIME_DESCENDING, false, _("GAME TIME, DESCENDING"), _U("\uF161 ")));

		mSortTypes.push_back(SortType(SYSTEM_RELEASEDATE_ASCENDING, true, _("SYSTEM, RELEASE YEAR, ASCENDING"), _U("\uF160 ")));
		mSortTypes.push_back(SortType(SYSTEM_RELEASEDATE_DESCENDING, false, _("SYSTEM, RELEASE YEAR, DESCENDING"), _U("\uF161 ")));
		mSortTypes.push_back(SortType(RELEASEDATE_SYSTEM_ASCENDING, true, _("RELEASE YEAR, SYSTEM, ASCENDING"), _U("\uF160 ")));
		mSortTypes.push_back(SortType(RELEASEDATE_SYSTEM_DESCENDING, false, _("RELEASE YEAR, SYSTEM, DESCENDING"), _U("\uF161 ")));
	}

	namespace
	{
		// The texts that Rust borrows for the time of the sort
		struct Texts
		{
			std::string name;
			std::string system;
			std::string created;
		};

		std::vector<std::string> ignoredArticles()
		{
			return Settings::IgnoreLeadingArticles() ? Utils::String::commaStringToVector(_("A,AN,THE")) : std::vector<std::string>();
		}
	}   // namespace

	void sort(std::vector<FileData*>& files, unsigned int sortId, const Rules& rules)
	{
		using Utils::RustText::view;

		// This sort is rarely used: the dates are not kept
		const bool needsDates = sortId == FILECREATION_DATE_ASCENDING || sortId == FILECREATION_DATE_DESCENDING;

		std::vector<Texts> texts(files.size());
		std::vector<EsSortedGame> games(files.size());
		for (size_t i = 0; i < files.size(); i++)
		{
			FileData* file = files[i];
			texts[i] = { file->getName(), file->getSourceFileData()->getSystemName(), needsDates ? Utils::FileSystem::getFileCreationDate(file->getPath()).getIsoString() : "" };

			const auto score = rules.scores != nullptr ? rules.scores->find(file) : std::map<FileData*, int>::const_iterator();
			const bool hasScore = rules.scores != nullptr && score != rules.scores->cend();
			games[i] = { std::as_const(*file).getMetadata().fields(), view(texts[i].name), view(texts[i].system), view(texts[i].created), file->getType() == FOLDER, file->getFavorite(), hasScore ? score->second : 0 };
		}

		const std::vector<std::string> articles = ignoredArticles();
		std::vector<EsText> words(articles.size());
		std::ranges::transform(articles, words.begin(), view);
		const EsSortRules esRules{ rules.favoritesFirst, rules.foldersFirst, rules.scores != nullptr, { words.data(), words.size() } };
		std::vector<uint32_t> places(files.size());
		es_game_order({ games.data(), games.size() }, sortId, &esRules, places.data());

		const std::vector<FileData*> unsorted = files;
		std::ranges::transform(places, files.begin(), [&unsorted](uint32_t place)
		    { return unsorted[place]; });
	}
};
