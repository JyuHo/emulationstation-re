#include "views/ViewController.h"

#include "Log.h"
#include "Settings.h"
#include "SystemData.h"
#include "ThemeData.h"
#include "Window.h"
#include "components/RustCanvas.h"
#include "utils/RustText.h"
#include "es_rust_ui_final_views.h"
#include "views/SystemView.h"
#include "views/gamelist/IGameListView.h"

#include <utility>

// The stage of the views.
//
// Rust has the camera, the fade and the times (rust/es-utils/src/view_stage.rs). Here the views are drawn, and the game
// starts once the current view has left.

Transform4x4f ViewController::camera() const
{
	return rustTransform(mSeen.camera);
}

void ViewController::playViewTransition()
{
	Vector3f target(Vector3f::Zero());
	if (mCurrentView)
	{
		mCurrentView->onShow();
		target = mCurrentView->getPosition();
	}

	std::string ofTheme;
	if (mState.system != nullptr && mState.system->getTheme() != nullptr)
		ofTheme = mState.system->getTheme()->getDefaultTransition();
	const std::string chosen = Settings::TransitionStyle();
	const auto transition = es_view_transition(Utils::RustText::view(chosen), Utils::RustText::view(ofTheme), Settings::PowerSaverMode() == "instant");

	if (es_stage_go(mStage.get(), &target.x(), transition))
		updateHelpPrompts();
}

void ViewController::update(int deltaTime)
{
	mSize = Vector2f(Renderer::getScreenWidth(), Renderer::getScreenHeight());

	if (mCurrentView)
		mCurrentView->update(deltaTime);

	updateSelf(deltaTime);
	updateStage(deltaTime);

	if (mDeferPlayViewTransitionTo != nullptr)
	{
		if (mCurrentView)
			mCurrentView->onHide();

		mCurrentView = std::exchange(mDeferPlayViewTransitionTo, nullptr);
		playViewTransition();
	}
}

void ViewController::updateStage(int deltaTime)
{
	switch (es_stage_update(mStage.get(), deltaTime, &mSize.x()))
	{
	case ES_STAGE_ARRIVED:
		updateHelpPrompts();
		break;
	case ES_STAGE_READY:
		startGame();
		break;
	case ES_STAGE_BACK:
		comeBackFromGame();
		break;
	case ES_STAGE_NOTHING:
		break;
	}
}

void ViewController::leaveForGame(StartingGame starting)
{
	mWindow->stopNotificationPopups();   // make sure we disable any existing info popup
	GuiComponent::isLaunchTransitionRunning = true;

	const std::string ofGames = Settings::GameTransitionStyle();
	const std::string ofLists = Settings::TransitionStyle();
	const auto style = es_launch_style(Utils::RustText::view(ofGames), Utils::RustText::view(ofLists), Settings::PowerSaverMode() == "instant");

	const bool isArriving = mSeen.isMoving;
	const Vector3f view = mCurrentView->getPosition();
	const EsStageLaunch launch = {
		{ view.x(), view.y(), view.z() },
		{ starting.center.x(), starting.center.y(), starting.center.z() },
		{ starting.targetSize.x(), starting.targetSize.y() },
		{ (float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight() },
		style
	};
	const bool showsPicture = es_stage_launch(mStage.get(), &launch);
	if (isArriving)
		updateHelpPrompts();
	if (showsPicture && !Settings::getInstance()->getBool("HideWindow"))
		mWindow->setCustomSplashScreen(starting.game->getImagePath(), starting.game->getName(), starting.game);

	mStarting = std::move(starting);
	mWindow->normalizeNextUpdate();   // Ensure the beginning of the animation plays
}

void ViewController::startGame()
{
	mStarting.isBiosMissing = mStarting.missingBios.valid() && mStarting.missingBios.get();
	if (mStarting.isBiosMissing)
	{
		es_stage_come_back(mStage.get(), false);
		return;
	}

	if (doLaunchGame(mStarting.game, mStarting.options))
	{
		GuiComponent::isLaunchTransitionRunning = false;

		Window* w = mWindow;
		mWindow->postToUiThread([w]()
		    { reloadAllGames(w, false); });
		return;
	}

	es_stage_come_back(mStage.get(), true);
	onFileChanged(mStarting.game, FILE_METADATA_CHANGED);
}

void ViewController::comeBackFromGame()
{
	GuiComponent::isLaunchTransitionRunning = false;
	mWindow->closeSplashScreen();
	updateHelpPrompts();

	const StartingGame starting = std::exchange(mStarting, {});
	if (starting.isBiosMissing)
		promptMissingBios(starting.game, starting.options, starting.center, starting.targetSize);
}

void ViewController::render(const Transform4x4f& parentTrans)
{
	renderViews(camera() * parentTrans);

	// the help bar is outside the camera, so it fades out instead of zooming with the view at launch
	if (mWindow->peekGui() == this)
		mWindow->renderHelpPromptsEarly(parentTrans, es_stage_help_opacity(mStage.get()));

	if (mSeen.fade != 0.0f)
		renderFade(parentTrans);
}

void ViewController::renderViews(const Transform4x4f& trans)
{
	if (!mSeen.isMoving && mCurrentView != nullptr)
	{
		mCurrentView->render(trans);
		return;
	}

	getSystemListView()->render(trans);

	const float screen[] = { (float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight() };
	for (const auto& [system, view] : mGameListViews)
	{
		const Vector3f place = view->getPosition();
		const Vector2f size = view->getSize();
		if (es_stage_shows(rustNumbers(trans), &place.x(), &size.x(), screen))
			view->render(trans);
	}
}

void ViewController::renderFade(const Transform4x4f& parentTrans)
{
	if (!Settings::getInstance()->getBool("HideWindow") && mSeen.isLocked)   // We're launching a game
	{
		mWindow->renderSplashScreen(mSeen.fade, false);
		return;
	}

	const unsigned int color = es_final_fade_color(mSeen.fade);   // black, more and more opaque
	Renderer::setMatrix(parentTrans);
	Renderer::drawRect(0.0f, 0.0f, Renderer::getScreenWidth(), Renderer::getScreenHeight(), color, color);
}
