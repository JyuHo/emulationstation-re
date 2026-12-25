// Cursor movement animation.
//
// onCursorChanged() moves the carousel and the extras layer towards the new
// selection, honoring the theme's transition direction and speed. The
// animation is restarted on every cursor change so fast scrolling stays
// responsive instead of queuing stale transitions.
#include "views/SystemView.h"

#include "animations/LambdaAnimation.h"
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

	// the shortest way can go over an end
	const int count = (int)mEntries.size();
	const float endPos = es_carousel_nearest(mCamOffset, (float)mCursor, (float)count);

	// animate mSystemInfo's opacity (fade out, wait, fade back in)
	cancelAnimation(1);
	cancelAnimation(2);

	const auto transition = es_systems_transition(Utils::RustText::view(Settings::TransitionStyle()), Utils::RustText::view(mExtraTransitionType));
	bool goFast = transition == ES_SYSTEMS_INSTANT || mSystemInfoDelay == 0;
	const float infoStartOpacity = mSystemInfo.getOpacity() / 255.f;

	Animation* infoFadeOut = new LambdaAnimation(
	    [infoStartOpacity, this](float t)
	    {
		    mSystemInfo.setOpacity((unsigned char)(Math::lerp(infoStartOpacity, 0.f, t) * 255));
	    },
	    (int)(infoStartOpacity * (goFast ? 10 : 150)));

	unsigned int gameCount = getSelected()->getGameCountInfo()->visibleGames;

	updateExtraTextBinding();

	// also change the text after we've fully faded out
	setAnimation(infoFadeOut, 0, [this, gameCount]
	    {
				if (!getSelected()->isGameSystem() && !getSelected()->isGroupSystem())
					mSystemInfo.setText(_("CONFIGURATION"));
				else if (mSystemInfoCountOnly)
					mSystemInfo.setText(std::to_string(gameCount));
				else
				{
					std::stringstream ss;
					char strbuf[256];

					if (getSelected() == CollectionSystemManager::get()->getCustomCollectionsBundle())
					{
						int collectionCount = getSelected()->getRootFolder()->getChildren().size();
						snprintf(strbuf, 256, ngettext("%i COLLECTION", "%i COLLECTIONS", collectionCount), collectionCount);
					}
					else if (getSelected()->hasPlatformId(PlatformIds::PLATFORM_IGNORE) && !getSelected()->isCollection())
						snprintf(strbuf, 256, ngettext("%i ITEM", "%i ITEMS", gameCount), gameCount);
					else
						snprintf(strbuf, 256, ngettext("%i GAME", "%i GAMES", gameCount), gameCount);

					ss << strbuf;
					mSystemInfo.setText(ss.str());
				}

				mSystemInfo.onShow(); }, false, 1);

	if (!mSystemInfo.hasStoryBoard())
	{
		Animation* infoFadeIn = new LambdaAnimation(
		    [this](float t)
		    {
			    mSystemInfo.setOpacity((unsigned char)(Math::lerp(0.f, 1.f, t) * 255));
		    },
		    goFast ? 10 : 300);

		// wait 600ms to fade in
		setAnimation(infoFadeIn, goFast ? 0 : mSystemInfoDelay, nullptr, false, 2);
	}

	// no need to animate transition, we're not going anywhere (probably mEntries.size() == 1)
	if (endPos == mCamOffset && endPos == mExtrasCamOffset)
		return;

	// tts
	if (state == CURSOR_STOPPED)
	{
		TextToSpeech::getInstance()->say(getSelected()->getFullName());
		Scripting::fireEvent("system-selected", getSelected()->getName());
	}

	if (mLastCursor == mCursor)
		return;

	int oldCursor = mLastCursor;
	mLastCursor = mCursor;

	bool move_carousel = Settings::getInstance()->getBool("MoveCarousel");
	if (Settings::PowerSaverMode() == "instant")
		move_carousel = false;

	const EsSystemsMove move = { mCamOffset, endPos, (float)count, transition, move_carousel };
	Animation* anim = new LambdaAnimation([this, move, oldCursor](float t)
	    {
		    const EsSystemsPlace place = es_systems_place(&move, t);
		    mCamOffset = place.carousel;
		    mExtrasCamOffset = place.extras;
		    mExtrasFadeOpacity = place.fade;
		    mExtrasFadeMove = place.shift;
		    mExtrasFadeOldCursor = move.transition == ES_SYSTEMS_FADE || move.transition == ES_SYSTEMS_FADE_AND_SLIDE ? oldCursor : -1; },
	    es_systems_duration(&move, mExtraTransitionSpeed));

	for (int i = 0; i < count; i++)
		if (i != oldCursor && i != mCursor)
			activateExtras(i, false);

	activateExtras(mCursor);

	setAnimation(anim, 0, [this]
	    {
			mExtrasFadeOpacity = 0.0f;
			mExtrasFadeMove = 0.0f;
			mExtrasFadeOldCursor = -1;

			int currentCursor = mCarousel.getCursorIndex();

			for (int i = 0; i < (int)mEntries.size(); i++)
				if (i != currentCursor)
					activateExtras(i, false); }, false, 0);
}
