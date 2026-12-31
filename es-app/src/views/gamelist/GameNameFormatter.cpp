#include "GameNameFormatter.h"

// Display name builder for gamelist entries (game_name.rs): prefixes the title with the value used by the
// current sort (genre, developer, publisher, players, rating or release year), appends the play time and
// the active system name, and adds the tags, language flag and feature icons (light gun, wheel,
// trackball, spinner, achievements, save states, manual, remote game). The icons and columns are
// enabled from the system settings and the sort mode, so folders and collections get their own
// prefix.

#include "SystemData.h"
#include "FileData.h"
#include "FileSorts.h"
#include "Settings.h"
#include "utils/StringUtil.h"

#include "LangParser.h"
#include "LocaleES.h"
#include "SaveStateRepository.h"
#include "CollectionSystemManager.h"
#include "FileTag.h"
#include "utils/RustTexts.h"
#include "es_rust.h"
#include "es_rust_ui_views.h"
#include "views/gamelist/GameNameFormatterHost.h"

std::string getLangFlag(const std::string& lang)
{
	std::string icon;
	es_flag_icon(Utils::RustText::view(lang), &icon, Utils::RustText::append);
	return icon;
}

GameNameFormatter::GameNameFormatter(SystemData* system)
{
	mSortId = system->getSortId();

	mShowCheevosIcon = system->getShowCheevosIcon() && system->getBoolSetting("ShowCheevosIcon");
	mShowFavoriteIcon = system->getShowFavoritesIcon();

	mShowManualIcon = system->getBoolSetting("ShowManualIcon");
	mShowSaveStates = system->getBoolSetting("ShowSaveStates");
	mShowVersionsIcon = Settings::getInstance()->getBool("GroupCloneGames") && system->getBoolSetting("ShowVersionsIcon");

	mShowGunIcon = system->getName() != "lightgun" && system->getBoolSetting("ShowGunIconOnGames");
	mShowWheelIcon = system->getName() != "wheel" && system->getBoolSetting("ShowWheelIconOnGames");
	mShowTrackballIcon = system->getName() != "trackball" && system->getBoolSetting("ShowTrackballIconOnGames");
	mShowSpinnerIcon = system->getName() != "spinner" && system->getBoolSetting("ShowSpinnerIconOnGames");

	mShowFlags = system->getShowFlags();
	mShowTags = system->getShowTags();

	GameNameHost::SystemNameContext nameContext = { system };
	const EsSystemNameHost nameHost = GameNameHost::systemNameHost(nameContext);
	mShowSystemName = es_game_name_system_name_shown(&nameHost);
}

std::string GameNameFormatter::getDisplayName(FileData* fd, bool showFolderIcon, bool favoriteIcon, bool tagIcons)
{
	FileData* source = fd->getSourceFileData();

	const bool isInCollections = fd->getType() != GAME && fd->getParent() != nullptr && fd->getParent()->getName() == "collections";
	const bool systemIsGame = mShowSystemName && !isInCollections && fd->getSystem()->isGameSystem();
	const bool showSystem = es_game_name_entry_shows_system(mShowSystemName, isInCollections, systemIsGame);

	std::vector<std::string> tags;
	if (tagIcons && (mShowTags == 0 || mShowTags == 1))
		tags = FileTag::getDisplayIcons(source->getMetadata(MetaDataId::Tags));

	std::string flag;
	if (mShowFlags == 1 || mShowFlags == 2)
		flag = getLangFlag(LangInfo::getFlag(fd->getMetadata(MetaDataId::Language), fd->getMetadata(MetaDataId::Region)));

	// in the order of EsShownGame::icons
	const bool icons[] = {
		mShowGunIcon && source->isLightGunGame(),
		mShowWheelIcon && source->isWheelGame(),
		mShowTrackballIcon && source->isTrackballGame(),
		mShowSpinnerIcon && source->isSpinnerGame(),
		mShowCheevosIcon && fd->hasCheevos(),
		mShowSaveStates && source->getSystem()->getSaveStateRepository()->hasSaveStates(fd),
		mShowManualIcon && (!fd->getMetadata(MetaDataId::Manual).empty() || !fd->getMetadata(MetaDataId::Magazine).empty()),
		fd->getType() == GAME && fd->isRemote()
	};

	const std::string name = fd->getName();
	const std::string system = showSystem ? source->getSystemName() : "";
	const std::string unknown = _("Unknown");
	const auto tagViews = Utils::RustText::views(tags);

	EsShownGame game = {};
	game.name = Utils::RustText::view(name);
	game.fields = fd->getMetadata().fields();
	game.source = source->getMetadata().fields();
	game.system = Utils::RustText::view(system);
	game.flag = Utils::RustText::view(flag);
	game.tags = { tagViews.data(), tagViews.size() };
	for (size_t i = 0; i < std::size(icons); i++)
		game.icons |= icons[i] ? 1u << i : 0u;
	game.flagSide = mShowFlags;
	game.tagSide = mShowTags;
	game.hasSystem = showSystem;
	game.hasVersions = mShowVersionsIcon && fd->hasVersions();
	game.isFavorite = favoriteIcon && mShowFavoriteIcon && fd->getFavorite();
	game.isFolder = fd->getType() == FOLDER;
	game.hasFolderIcon = showFolderIcon;

	std::string shown;
	es_game_shown_name(&game, mSortId, Utils::RustText::view(unknown), &shown, Utils::RustText::append);
	return shown;
}
