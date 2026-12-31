// Launching a parent / clone group: its default version, or the version picked in a list.
// Adapted from batocera-emulationstation 874d7925a.
#include "views/ViewController.h"

#include "views/gamelist/IGameListView.h"
#include "guis/GuiSaveState.h"
#include "guis/GuiSettings.h"
#include "GameVersions.h"
#include "LocaleES.h"
#include "SaveStateRepository.h"
#include "SystemData.h"
#include "Window.h"
#include "utils/RustText.h"
#include "es_rust_ui_views.h"
#include "views/ViewControllerSaveStateHost.h"

void ViewController::onDefaultVersionChanged(FileData* newEntry)
{
	// The group's entry changes in its system and in the collections: repopulate them, keeping the cursor on the group
	for (auto& gameListView : mGameListViews)
	{
		FileData* cursor = gameListView.second->getCursor();
		gameListView.second->repopulate();

		if (cursor != nullptr && !cursor->isPlaceHolder())
			gameListView.second->setCursor(cursor);
	}

	auto view = dynamic_cast<IGameListView*>(mCurrentView.get());
	if (view == nullptr)
		return;

	FileData* group = newEntry->getVersionGroupParent();
	for (auto entry : view->getFileDataEntries())
	{
		if (entry->getType() == GAME && entry->getVersionGroupParent() == group)
		{
			view->setCursor(entry);
			break;
		}
	}
}

// Save states asked at launch: always (1), or when the game has some (2)
bool ViewController::askSaveStateAtLaunch(FileData* game, bool force)
{
	ViewSaveStateHost::SaveStateContext context = { game };
	const EsSaveStateHost host = ViewSaveStateHost::host(context);
	return es_view_ask_save_state_at_launch(&host, force);
}

void ViewController::launchVersion(FileData* version, LaunchGameOptions options, Vector3f center, Vector2f targetSize)
{
	bool force = options.forceShowSaveState;
	options.versionSelected = true;
	options.forceShowSaveState = false;

	if (!askSaveStateAtLaunch(version, force))
	{
		launch(version, options, center, targetSize);
		return;
	}

	mWindow->pushGui(new GuiSaveState(mWindow, version, [this, version, options, center, targetSize](SaveState* state)
	    {
		LaunchGameOptions withState = options;
		withState.saveStateInfo = state;
		launch(version, withState, center, targetSize); }));
}

void ViewController::showVersionSelector(FileData* game, const LaunchGameOptions& options, Vector3f center, Vector2f targetSize)
{
	FileData* parent = game->getVersionGroupParent();

	GuiSettings* menu = new GuiSettings(mWindow, _("SELECT VERSION"));
	menu->setSubTitle(GameVersions::label(parent));

	for (auto version : GameVersions::versionsOf(game))
	{
		menu->addWithDescription(GameVersions::label(version), GameVersions::badges(version), nullptr, [this, version, menu, options, center, targetSize]
		    {
			launchVersion(version, options, center, targetSize);
			menu->close(); });
	}

	mWindow->pushGui(menu);
}

bool ViewController::launchGroupVersion(FileData*& game, LaunchGameOptions& options, Vector3f center, Vector2f targetSize)
{
	if (options.versionSelected || game == nullptr)
		return false;

	const bool hasVersions = game->hasVersions();
	const bool askAtLaunch = hasVersions && game->askVersionAtLaunch();
	switch (es_view_pick_version(false, hasVersions, askAtLaunch))
	{
	case EsVersionPick::Selector:
		showVersionSelector(game, options, center, targetSize);
		return true;
	case EsVersionPick::Default:
		game = game->getDefaultVersion();
		options.versionSelected = true;
		return false;
	case EsVersionPick::Given:
		return false;
	}

	return false;
}
