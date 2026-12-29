// Base of the image and video screensavers: the date and time labels, the opacity shared with the
// derived classes, and the update/render of the labels. The layout, the date format and the render
// order are decided in rust/es-utils/src/screensaver/view.rs; the components stay here.
#include "SystemScreenSaver.h"
#include "SystemScreenSaverInternal.h"

#include "FileData.h"
#include "ScreenSaverHost.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "es_rust_screensaver.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "utils/RustText.h"

#include <string>

namespace
{
	EsSaverScreen currentScreen()
	{
		return { Renderer::getScreenWidth(), Renderer::getScreenHeight(), Renderer::getScreenProportion(), Renderer::isVerticalScreen() };
	}

	std::string gameSaverText(const EsGameSaver* state, void (*getter)(const EsGameSaver*, void*, EsAppend))
	{
		std::string out;
		getter(state, &out, Utils::RustText::append);
		return out;
	}

	TextComponent* makeLabel(Window* window, const EsSaverLabelPlan& plan, const std::string& fontPath, const std::string& text)
	{
		TextComponent* label = new TextComponent(window);
		label->setPosition(plan.x, plan.y);
		label->setSize(plan.width, plan.height);
		label->setHorizontalAlignment(plan.horizontal == 0 ? ALIGN_LEFT : ALIGN_CENTER);
		label->setVerticalAlignment(ALIGN_CENTER);
		label->setColor(plan.color);
		label->setGlowColor(plan.glowColor);
		label->setGlowSize(plan.glowSize);
		if (plan.useFontObject)
			label->setFont(Font::get(plan.fontSize, fontPath));
		else
			label->setFont(fontPath, plan.fontSize);
		label->setText(text);
		return label;
	}

	void applyViewport(Renderer::Rect& viewport, const EsSaverGamePlan& plan)
	{
		viewport = Renderer::Rect(plan.viewportX, plan.viewportY, plan.viewportWidth, plan.viewportHeight);
	}
}   // namespace

GameScreenSaverBase::GameScreenSaverBase(Window* window)
    : GuiComponent(window)
{
	mDecoration = nullptr;
	mMarquee = nullptr;
	mLabelGame = nullptr;
	mLabelSystem = nullptr;
	mLabelDate = nullptr;
	mLabelTime = nullptr;

	EsSaverGamePlan plan = {};
	mState = es_game_saver_new(screenSaverHost(), currentScreen(), &plan);
	applyViewport(mViewport, plan);

	const std::string fontPath = gameSaverText(mState, es_game_saver_font_path);

	if (plan.date.present)
		mLabelDate = makeLabel(mWindow, plan.date, fontPath, "");
	if (plan.time.present)
		mLabelTime = makeLabel(mWindow, plan.time, fontPath, "");
}

GameScreenSaverBase::~GameScreenSaverBase()
{
	if (mMarquee != nullptr)
	{
		delete mMarquee;
		mMarquee = nullptr;
	}

	if (mDecoration != nullptr)
	{
		delete mDecoration;
		mDecoration = nullptr;
	}

	if (mLabelGame != nullptr)
	{
		delete mLabelGame;
		mLabelGame = nullptr;
	}

	if (mLabelSystem != nullptr)
	{
		delete mLabelSystem;
		mLabelSystem = nullptr;
	}

	if (mLabelDate != nullptr)
	{
		delete mLabelDate;
		mLabelDate = nullptr;
	}

	if (mLabelTime != nullptr)
	{
		delete mLabelTime;
		mLabelTime = nullptr;
	}

	es_game_saver_free(mState);
}

// The labels are drawn in the order the screensaver shows them: the marquee (or the game name) in
// the middle band, the system name below unless a bezel already carries it, then the decoration,
// the date and the time. Every label follows mOpacity except the date and time, which stay legible
// during a fade.
void GameScreenSaverBase::render(const Transform4x4f& transform)
{
	EsSaverGameRender plan = {};
	es_game_saver_render(mState, screenSaverHost(), &plan);

	if (plan.showMarquee && mMarquee)
	{
		mMarquee->setOpacity(plan.marqueeOpacity);
		mMarquee->render(transform);
	}
	else if (plan.showGameLabel && mLabelGame)
	{
		mLabelGame->setOpacity(plan.gameLabelOpacity);
		mLabelGame->render(transform);
	}

	if (plan.showSystemLabel && mLabelSystem)
	{
		mLabelSystem->setOpacity(plan.systemLabelOpacity);
		mLabelSystem->render(transform);
	}

	if (plan.showDecoration && mDecoration)
	{
		mDecoration->setOpacity(plan.decorationOpacity);
		mDecoration->render(transform);
	}

	if (plan.showDate && mLabelDate)
	{
		mLabelDate->setOpacity(plan.dateOpacity);
		mLabelDate->render(transform);
	}

	if (plan.showTime && mLabelTime)
	{
		mLabelTime->setOpacity(plan.timeOpacity);
		mLabelTime->render(transform);
	}
}

void GameScreenSaverBase::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	std::string date;
	std::string time;
	if (es_game_saver_update(mState, deltaTime, screenSaverHost(), &date, Utils::RustText::append, &time, Utils::RustText::append))
	{
		if (mLabelDate)
			mLabelDate->setText(date);

		if (mLabelTime)
			mLabelTime->setText(time);
	}
}

void GameScreenSaverBase::setOpacity(unsigned char opacity)
{
	es_game_saver_set_opacity(mState, opacity);
	mOpacity = opacity;
}
