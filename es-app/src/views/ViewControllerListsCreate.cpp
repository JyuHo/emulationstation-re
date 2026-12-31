// Game list and system view creation.
//
// Builds the game list view matching the system's configured view type, keeps
// one instance per system, and reloads its theme when the global theme
// changes. Popup game lists are created on demand for collection pickers.
// The list type is resolved from the system theme (basic, detailed, grid,
// video or carousel), with the basic list kept as the safe fallback.
#include "views/ViewController.h"

#include "guis/GuiMenu.h"
#include "views/gamelist/DetailedGameListView.h"
#include "views/gamelist/IGameListView.h"
#include "views/gamelist/GridGameListView.h"
#include "views/gamelist/VideoGameListView.h"
#include "views/gamelist/CarouselGameListView.h"
#include "views/SystemView.h"
#include "views/UIModeController.h"
#include "FileFilterIndex.h"
#include "Log.h"
#include "Scripting.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "guis/GuiDetectDevice.h"
#include "SystemConf.h"
#include "AudioManager.h"
#include "FileSorts.h"
#include "CollectionSystemManager.h"
#include "guis/GuiImageViewer.h"
#include "guis/GuiRommDownload.h"
#include "guis/GuiRommSaves.h"
#include "guis/GuiRommBios.h"
#include "romm/RommBios.h"
#include "romm/RommCatalog.h"
#include "romm/RommSaves.h"
#include "ApiSystem.h"
#include "guis/GuiMsgBox.h"
#include "utils/ThreadPool.h"
#include <SDL3/SDL_timer.h>
#include "TextToSpeech.h"
#include "VolumeControl.h"
#include "guis/GuiNetPlay.h"
#include "Gamelist.h"
#include "utils/RustText.h"
#include "es_rust.h"
#include "es_rust_ui_views.h"

namespace
{
	struct ViewFilesContext
	{
		FolderData* folder;
		std::vector<FileData*> files;
		bool loaded = false;
	};

	size_t viewFileCount(void* context) noexcept
	{
		auto* seen = static_cast<ViewFilesContext*>(context);
		if (!seen->loaded)
		{
			seen->files = seen->folder->getFilesRecursive(GAME | FOLDER);
			seen->loaded = true;
		}
		return seen->files.size();
	}

	bool viewFileHasVideo(void* context, size_t index) noexcept
	{
		const auto& files = static_cast<ViewFilesContext*>(context)->files;
		return index < files.size() && !files[index]->getVideoPath().empty();
	}

	bool viewFileHasThumbnail(void* context, size_t index) noexcept
	{
		const auto& files = static_cast<ViewFilesContext*>(context)->files;
		return index < files.size() && !files[index]->getThumbnailPath().empty();
	}
}   // namespace

// The view that the settings and the theme ask for. The text of its name is one of those of wanted
static EsGameViewChoice chooseGameView(ThemeData* theme, const EsGameViewWanted& wanted)
{
	const std::vector<std::string> names = { Utils::RustText::text(wanted.everywhere), Utils::RustText::text(wanted.here), Utils::RustText::text(wanted.byDefault), "grid", "video", "gamecarousel" };

	std::vector<std::string> bases;
	for (const auto& name : names)
		bases.push_back(theme->isCustomView(name) ? theme->getCustomViewBaseType(name) : "");

	std::vector<EsGameView> views;
	for (size_t i = 0; i < names.size(); i++)
		if (theme->hasView(names[i]))
			views.push_back({ Utils::RustText::view(names[i]), Utils::RustText::view(bases[i]) });

	return es_game_view_choose({ views.data(), views.size() }, &wanted);
}

// Without a choice, a system whose games have videos or thumbnails gets a view that shows them
ViewController::GameListViewType ViewController::findGameListViewType(SystemData* system, bool looksForVideos, bool looksForThumbnails, GameListViewType otherwise)
{
	ViewFilesContext context = { system->getRootFolder(), {}, false };
	const EsViewFiles files = { &context, viewFileCount, viewFileHasVideo, viewFileHasThumbnail };
	return static_cast<GameListViewType>(es_game_view_find_kind(looksForVideos, looksForThumbnails, static_cast<uint8_t>(otherwise), &files));
}

std::shared_ptr<IGameListView> ViewController::getGameListView(SystemData* system, bool loadIfnull, const std::function<void()>& createAsPopupAndSetExitFunction)
{
	if (createAsPopupAndSetExitFunction == nullptr)
	{
		// if we already made one, return that one
		auto exists = mGameListViews.find(system);
		if (exists != mGameListViews.cend())
			return exists->second;

		if (!loadIfnull)
			return nullptr;

		system->setUIModeFilters();
		system->updateDisplayedGameCount();
	}

	// if we didn't, make it, remember it, and return it
	std::shared_ptr<IGameListView> view;

	const std::string everywhere = Settings::getInstance()->getString("GamelistViewStyle");
	const std::string here = system->getSystemViewMode();
	const std::string byDefault = system->getTheme()->getDefaultView();

	const auto choice = chooseGameView(system->getTheme().get(), { Utils::RustText::view(everywhere), Utils::RustText::view(here), Utils::RustText::view(byDefault) });
	const std::string customThemeName = Utils::RustText::text(choice.name);
	const auto selectedViewType = findGameListViewType(system, choice.looksForVideos, choice.looksForThumbnails, static_cast<GameListViewType>(choice.kind));

	Vector2f gridSizeOverride = system->getGridSizeOverride();
	if (gridSizeOverride == Vector2f(0, 0) && choice.hasCommonGrid)
		gridSizeOverride = Vector2f::parseString(Settings::getInstance()->getString("DefaultGridSize"));

	// Create the view
	switch (selectedViewType)
	{
	case VIDEO:
		view = std::shared_ptr<IGameListView>(new VideoGameListView(mWindow, system->getRootFolder()));
		break;
	case DETAILED:
		view = std::shared_ptr<IGameListView>(new DetailedGameListView(mWindow, system->getRootFolder()));
		break;
	case GRID:
		view = std::shared_ptr<IGameListView>(new GridGameListView(mWindow, system->getRootFolder(), system->getTheme(), customThemeName, gridSizeOverride));
		break;
	case GAMECAROUSEL:
		view = std::shared_ptr<IGameListView>(new CarouselGameListView(mWindow, system->getRootFolder()));
		break;
	default:
		view = std::shared_ptr<IGameListView>(new BasicGameListView(mWindow, system->getRootFolder()));
		break;
	}

	if (selectedViewType != GRID)
	{
		// GridGameListView theme needs to be loaded before populating.

		if (!customThemeName.empty())
			view->setThemeName(customThemeName);

		view->setTheme(system->getTheme());
	}

	ISimpleGameListView* simpleListView = dynamic_cast<ISimpleGameListView*>(view.get());

	if (createAsPopupAndSetExitFunction != nullptr && simpleListView != nullptr)
	{
		if (mCurrentView)
		{
			mCurrentView->onHide();
			view->setPosition(mCurrentView->getPosition());
		}

		simpleListView->setPopupContext(view, mCurrentView, system->getIndex(true)->getTextFilter(), createAsPopupAndSetExitFunction);

		mCurrentView = view;
		mCurrentView->onShow();
		mCurrentView->topWindow(true);
	}
	else
	{
		int id = getSystemId(system);
		view->setPosition(id * (float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight() * 2);

		addChild(view.get());
		mGameListViews[system] = view;
	}

	return view;
}
