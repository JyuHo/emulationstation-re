// Cursor movement animation.
//
// onCursorChanged() moves the carousel and the extras layer towards the new
// selection, honoring the theme's transition direction and speed. The
// animation is restarted on every cursor change so fast scrolling stays
// responsive instead of queuing stale transitions.
#include "views/SystemView.h"

#include "guis/GuiMsgBox.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include "Log.h"
#include "Scripting.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "LocaleES.h"
#include "ApiSystem.h"
#include "SystemConf.h"
#include "guis/GuiMenu.h"
#include "AudioManager.h"
#include "Log.h"
#include "components/VideoComponent.h"
#include "components/VideoVlcComponent.h"
#include "guis/GuiNetPlay.h"
#include "SystemRandomPlaylist.h"
#include "playlists/M3uPlaylist.h"
#include "CollectionSystemManager.h"
#include "resources/TextureDataManager.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "TextToSpeech.h"
#include "BindingManager.h"
#include "guis/GuiRetroAchievements.h"
#include "components/CarouselComponent.h"
#include "utils/RustText.h"
#include "es_rust.h"

void SystemView::onCursorChanged(const CursorState& state)
{
	if (mCarousel.size() == 0)
		return;

	int mCursor = mCarousel.getCursorIndex();

	if (AudioManager::isInitialized())
		AudioManager::getInstance()->changePlaylist(getSelected()->getTheme());

	Utils::FileSystem::preloadFileSystemCache(mEntries.at(mCursor).object->getRootFolder()->getPath(), true);

	// update help style
	updateHelpPrompts();

	updateExtraTextBinding();

	const EsSystemsSelection selected = selection();
	const EsSystemsChange change = es_systems_select(mStage.get(), &selected);

	// no need to animate transition, we're not going anywhere (probably mEntries.size() == 1)
	if (!change.isMoving)
		return;

	// tts
	if (state == CURSOR_STOPPED)
	{
		TextToSpeech::getInstance()->say(getSelected()->getFullName());
		Scripting::fireEvent("system-selected", getSelected()->getName());
	}

	if (!change.isNew)
		return;

	for (int i = 0; i < selected.count; i++)
		if (i != change.last && i != selected.cursor)
			activateExtras(i, false);

	activateExtras(selected.cursor);
	if (change.isInterrupted)
		hideOtherExtras();
}

// The selected system, with what the settings and the theme say of the move to it
EsSystemsSelection SystemView::selection()
{
	const std::string chosen = Settings::TransitionStyle();
	return {
		.cursor = mCarousel.getCursorIndex(),
		.count = (int)mEntries.size(),
		.time = mExtraTransitionSpeed,
		.informationWait = mSystemInfoDelay,
		.transition = es_systems_transition(Utils::RustText::view(chosen), Utils::RustText::view(mExtraTransitionType)),
		.movesCarousel = Settings::getInstance()->getBool("MoveCarousel") && Settings::PowerSaverMode() != "instant",
		.informationOpacity = mSystemInfo.getOpacity(),
		.hasStoryboard = mSystemInfo.hasStoryBoard()
	};
}

// What the stage does after a frame
void SystemView::showStage(const EsSystemsUpdate& update)
{
	if (update.isArrived)
		hideOtherExtras();

	if (update.hasInformationOpacity)
		mSystemInfo.setOpacity(update.informationOpacity);

	// the text changes once it has faded out
	if (update.isInformationGone)
	{
		mSystemInfo.setText(informationText());
		mSystemInfo.onShow();
	}
}

void SystemView::hideOtherExtras()
{
	const int cursor = mCarousel.getCursorIndex();
	for (int i = 0; i < (int)mEntries.size(); i++)
		if (i != cursor)
			activateExtras(i, false);
}

std::string SystemView::informationText()
{
	SystemData* system = getSelected();
	if (!system->isGameSystem() && !system->isGroupSystem())
		return _("CONFIGURATION");

	const unsigned int gameCount = system->getGameCountInfo()->visibleGames;
	if (mSystemInfoCountOnly)
		return std::to_string(gameCount);

	const auto countOf = [](const char* text, int count)
	{
		char buffer[256];
		snprintf(buffer, sizeof(buffer), text, count);
		return std::string(buffer);
	};
	if (system == CollectionSystemManager::get()->getCustomCollectionsBundle())
	{
		const int collectionCount = system->getRootFolder()->getChildren().size();
		return countOf(ngettext("%i COLLECTION", "%i COLLECTIONS", collectionCount), collectionCount);
	}
	if (system->hasPlatformId(PlatformIds::PLATFORM_IGNORE) && !system->isCollection())
		return countOf(ngettext("%i ITEM", "%i ITEMS", gameCount), gameCount);
	return countOf(ngettext("%i GAME", "%i GAMES", gameCount), gameCount);
}
