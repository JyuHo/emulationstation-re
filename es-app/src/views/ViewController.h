#pragma once
#ifndef ES_APP_VIEWS_VIEW_CONTROLLER_H
#define ES_APP_VIEWS_VIEW_CONTROLLER_H

#include "renderers/Renderer.h"
#include "FileData.h"
#include "GuiComponent.h"
#include "es_rust_stage.h"
#include "views/StartingGame.h"
#include <vector>
#include <functional>
#include <future>
#include <memory>

class IGameListView;
class ISimpleGameListView;
class SystemData;
class SystemView;
class Window;

// Used to smoothly transition the camera between multiple views (e.g. from system to system, from gamelist to gamelist).
class ViewController : public GuiComponent
{
  public:
	enum ViewMode
	{
		NOTHING,
		START_SCREEN,
		SYSTEM_SELECT,
		GAME_LIST
	};

	static void init(Window* window);
	static void deinit();

	static bool hasInstance()
	{
		return sInstance != nullptr;
	}

	static void saveState();

	static ViewController* get();

	~ViewController() override;

	// Try to completely populate the GameListView map.
	// Caches things so there's no pauses during transitions.
	void preload();

	// If a basic view detected a metadata change, it can request to recreate
	// the current gamelist view (as it may change to be detailed).
	void reloadGameListView(IGameListView* gamelist);
	inline void reloadGameListView(SystemData* system)
	{
		reloadGameListView(getGameListView(system).get());
	}
	void reloadSystemListViewTheme(SystemData* system);

	void reloadAll(Window* window = nullptr, bool reloadTheme = true);   // Reload everything with a theme.  Used when the "ThemeSet" setting changes.

	// Navigation.
	void goToNextGameList();
	void goToPrevGameList();
	void goToGameList(SystemData* system, bool forceImmediate = false);
	bool goToGameList(const std::string& systemName, bool forceImmediate = false);
	void goToSystemView(SystemData* system, bool forceImmediate = false);
	void goToSystemView(std::string& systemName, bool forceImmediate = false, ViewMode mode = SYSTEM_SELECT);
	void goToStart(bool forceImmediate = false);
	void ReloadAndGoToStart();

	void onFileChanged(FileData* file, FileChangeType change);

	// Parent / clone groups (ViewControllerVersions.cpp): the entry of a group changed, or its version list
	void onDefaultVersionChanged(FileData* newEntry);
	void showVersionSelector(FileData* game, const LaunchGameOptions& options, Vector3f center, Vector2f targetSize);
	static bool askSaveStateAtLaunch(FileData* game, bool force = false);

	// Plays a nice launch effect and launches the game at the end of it.
	// Once the game terminates, plays a return effect.
	void launch(FileData* game, LaunchGameOptions options, Vector3f centerCameraOn = Vector3f(Renderer::getScreenWidth() / 2.0f, Renderer::getScreenHeight() / 2.0f, 0), Vector2f targetSize = Vector2f::Zero(), bool allowCheckLaunchOptions = true);
	void launch(FileData* game, Vector3f centerCameraOn = Vector3f(Renderer::getScreenWidth() / 2.0f, Renderer::getScreenHeight() / 2.0f, 0), Vector2f targetSize = Vector2f::Zero())
	{
		launch(game, LaunchGameOptions(), centerCameraOn, targetSize);
	}

	bool input(InputConfig* config, Input input) override;
	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;

	enum GameListViewType
	{
		AUTOMATIC,
		BASIC,
		DETAILED,
		GRID,
		VIDEO,
		GAMECAROUSEL
	};

	struct State
	{
		ViewMode viewing;

		inline SystemData* getSystem() const
		{
			assert(viewing == GAME_LIST || viewing == SYSTEM_SELECT);
			return system;
		}

	  private:
		friend ViewController;
		SystemData* system;
	};

	inline const State& getState() const
	{
		return mState;
	}

	std::vector<HelpPrompt> getHelpPrompts() override;
	HelpStyle getHelpStyle() override;

	std::shared_ptr<IGameListView> getGameListView(SystemData* system, bool loadIfnull = true, const std::function<void()>& createAsPopupAndSetExitFunction = nullptr);
	std::shared_ptr<SystemView> getSystemListView();
	void removeGameListView(SystemData* system);

	void onThemeChanged(const std::shared_ptr<ThemeData>& theme);

	void onShow() override;
	void onScreenSaverActivate() override;
	void onScreenSaverDeactivate() override;

	SystemData* getSelectedSystem();
	ViewMode getViewMode();
	bool isInTransition() const
	{
		return mSeen.isMoving;
	}

	static void reloadAllGames(Window* window, bool deleteCurrentGui = false, bool doCallExternalTriggers = false, bool updateGameLists = false);

	void setActiveView(std::shared_ptr<GuiComponent> view);

	bool hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult = nullptr) override;

  private:
	bool launchGroupVersion(FileData*& game, LaunchGameOptions& options, Vector3f center, Vector2f targetSize);
	void launchVersion(FileData* version, LaunchGameOptions options, Vector3f center, Vector2f targetSize);
	ViewController(Window* window);
	static ViewController* sInstance;

	// The stage, in Rust: where the camera is, the transitions between the views and the start of a game
	Transform4x4f camera() const;
	void playViewTransition();
	void updateStage(int deltaTime);
	void renderViews(const Transform4x4f& trans);
	void renderFade(const Transform4x4f& parentTrans);

	void leaveForGame(StartingGame starting);
	void startGame();
	void comeBackFromGame();

	bool doLaunchGame(FileData* game, LaunchGameOptions options);
	bool checkLaunchOptions(FileData* game, const LaunchGameOptions& options, Vector3f center, Vector2f targetSize);
	std::shared_future<bool> checkMissingBiosAsync(FileData* game);
	void promptMissingBios(FileData* game, const LaunchGameOptions& options, Vector3f center, Vector2f targetSize);
	int getSystemId(SystemData* system);
	static GameListViewType findGameListViewType(SystemData* system, bool looksForVideos, bool looksForThumbnails, GameListViewType otherwise);
	void changeVolume(int increment);

	std::shared_ptr<GuiComponent> mCurrentView;
	std::map<SystemData*, std::shared_ptr<IGameListView>> mGameListViews;
	std::shared_ptr<SystemView> mSystemListView;

	std::unique_ptr<EsStage, decltype(&es_stage_free)> mStage;
	const EsStageSeen& mSeen;
	StartingGame mStarting;
	std::shared_ptr<GuiComponent> mDeferPlayViewTransitionTo;
	State mState;
};

#endif   // ES_APP_VIEWS_VIEW_CONTROLLER_H
