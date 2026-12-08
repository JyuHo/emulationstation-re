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

	float startPos = mCamOffset;

	float posMax = (float)mEntries.size();
	float target = (float)mCursor;

	// what's the shortest way to get to our target?
	// it's one of these...

	float endPos = target;   // directly
	float dist = abs(endPos - startPos);

	if (abs(target + posMax - startPos) < dist)
		endPos = target + posMax;   // loop around the end (0 -> max)
	if (abs(target - posMax - startPos) < dist)
		endPos = target - posMax;   // loop around the start (max - 1 -> -1)

	// animate mSystemInfo's opacity (fade out, wait, fade back in)
	cancelAnimation(1);
	cancelAnimation(2);

	std::string defaultTransition = mExtraTransitionType;
	float transitionSpeed = mExtraTransitionSpeed;

	std::string transition_style = Settings::TransitionStyle();
	if (transition_style == "auto")
	{
		if (defaultTransition == "instant" || defaultTransition == "fade" || defaultTransition == "slide" || defaultTransition == "fade & slide")
			transition_style = defaultTransition;
		else
			transition_style = "slide";
	}

	bool goFast = transition_style == "instant" || mSystemInfoDelay == 0;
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
	if (!mLockExtraChanges)
	{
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
	}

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

	Animation* anim;
	bool move_carousel = Settings::getInstance()->getBool("MoveCarousel");
	if (Settings::PowerSaverMode() == "instant")
		move_carousel = false;

	bool lockExtraChanges = mLockExtraChanges;

	if (transition_style == "fade" || transition_style == "fade & slide")
	{
		anim = new LambdaAnimation([this, lockExtraChanges, startPos, endPos, posMax, move_carousel, oldCursor, transition_style](float t)
		    {
			    mExtrasFadeOldCursor = oldCursor;

			    float f = Math::lerp(startPos, endPos, Math::easeOutQuint(t));

			    if (f < 0)
				    f += posMax;
			    if (f >= posMax)
				    f -= posMax;

			    if (!mLockCamOffsetChanges)
				    this->mCamOffset = move_carousel ? f : endPos;

			    if (!lockExtraChanges)
			    {
				    this->mExtrasFadeOpacity = Math::lerp(1, 0, Math::easeOutQuint(t));

				    if (transition_style == "fade & slide")
					    this->mExtrasFadeMove = Math::lerp(1, 0, Math::easeOutCubic(t));

				    this->mExtrasCamOffset = endPos;
			    } },
		    transitionSpeed);
	}
	else if (transition_style == "slide")
	{
		anim = new LambdaAnimation([this, lockExtraChanges, startPos, endPos, posMax, move_carousel](float t)
		    {
			    float f = Math::lerp(startPos, endPos, Math::easeOutQuint(t));
			    if (f < 0)
				    f += posMax;
			    if (f >= posMax)
				    f -= posMax;

			    if (!mLockCamOffsetChanges)
				    this->mCamOffset = move_carousel ? f : endPos;

			    if (!lockExtraChanges)
				    this->mExtrasCamOffset = f; },
		    transitionSpeed);
	}
	else   // instant
	{
		anim = new LambdaAnimation([this, lockExtraChanges, startPos, endPos, posMax, move_carousel](float t)
		    {
			    float f = Math::lerp(startPos, endPos, Math::easeOutQuint(t));
			    if (f < 0)
				    f += posMax;
			    if (f >= posMax)
				    f -= posMax;

			    if (!mLockCamOffsetChanges)
				    this->mCamOffset = move_carousel ? f : endPos;

			    if (!lockExtraChanges)
				    this->mExtrasCamOffset = endPos; },
		    move_carousel ? transitionSpeed : 1);
	}

	if (!mLockExtraChanges)
	{
		for (int i = 0; i < (int)mEntries.size(); i++)
			if (i != oldCursor && i != mCursor)
				activateExtras(i, false);

		activateExtras(mCursor);
	}

	setAnimation(anim, 0, [this, lockExtraChanges]
	    {
			if (!lockExtraChanges)
			{
				mExtrasFadeOpacity = 0.0f;
				mExtrasFadeMove = 0.0f;
				mExtrasFadeOldCursor = -1;

				int currentCursor = mCarousel.getCursorIndex();

				for (int i = 0; i < (int)mEntries.size(); i++)
					if (i != currentCursor)
						activateExtras(i, false);
			} }, false, 0);
}
