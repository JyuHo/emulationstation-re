// Decorations of a screensaver game: the bezel of the selected decoration set (with its .info
// viewport), the marquee, and the game and system labels shown at the bottom. The selection of the
// set, the viewport calculation and the label layout are in rust/es-utils/src/screensaver/view.rs.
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
}   // namespace

// The decoration set is a themed bezel: "systems" prefers the bezel the system is configured with,
// then the default set, then the unglazed one, and its .info file gives the viewport inside the
// bezel where the game is shown. The marquee replaces the game name when the game has one, and the
// game and system labels use the menu font at the size of the current viewport.
void GameScreenSaverBase::setGame(FileData* game)
{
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

	EsSaverGamePlan plan = {};
	es_game_saver_set_game(mState, screenSaverHost(), reinterpret_cast<uint64_t>(game), currentScreen(), &plan);
	mViewport = Renderer::Rect(plan.viewportX, plan.viewportY, plan.viewportWidth, plan.viewportHeight);

	if (plan.hasDecoration)
	{
		mDecoration = new ImageComponent(mWindow, true);
		mDecoration->setImage(gameSaverText(mState, es_game_saver_decoration_path));
		mDecoration->setOrigin(0.5f, 0.5f);
		mDecoration->setPosition(plan.decorationX, plan.decorationY);
		mDecoration->setMaxSize(plan.decorationMaxWidth, plan.decorationMaxHeight);
	}

	const std::string fontPath = gameSaverText(mState, es_game_saver_font_path);

	if (plan.hasMarquee)
	{
		mMarquee = new ImageComponent(mWindow, true);
		mMarquee->setImage(gameSaverText(mState, es_game_saver_marquee_path));
		mMarquee->setOrigin(0.5f, 0.5f);
		mMarquee->setPosition(plan.marqueeX, plan.marqueeY);
		mMarquee->setMaxSize(plan.marqueeMaxWidth, plan.marqueeMaxHeight);
	}

	if (plan.gameLabel.present)
		mLabelGame = makeLabel(mWindow, plan.gameLabel, fontPath, gameSaverText(mState, es_game_saver_game_text));

	if (plan.systemLabel.present)
		mLabelSystem = makeLabel(mWindow, plan.systemLabel, fontPath, gameSaverText(mState, es_game_saver_system_text));
}
