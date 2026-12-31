#include "guis/GuiGameOptions.h"

#include "LocaleES.h"
#include "ThemeData.h"
#include "es_rust_ui_more.h"
#include "math/Misc.h"
#include "renderers/Renderer.h"

void GuiGameOptions::setupSize()
{
	const bool fullScreen = Renderer::ScreenSettings::fullScreenMenus();
	const float screenWidth = Renderer::getScreenWidth();
	const float screenHeight = Renderer::getScreenHeight();
	const float textWidth = ThemeData::getMenuTheme()->Text.font->sizeText("S").x();
	EsGameOptionsPanel panel = es_game_options_panel(screenWidth, screenHeight, fullScreen, textWidth, mMenu.getSize().x(), mMenu.getSize().y());

	if (fullScreen)
	{
		mMenu.addButton(_("BACK"), _("go back"), [this]
		    { close(); });

		mMenu.setMaxHeight(panel.maxHeight);
		setSize(panel.width, panel.height);
		panel = es_game_options_panel(screenWidth, screenHeight, true, textWidth, mMenu.getSize().x(), mMenu.getSize().y());
		mMenu.animateTo(Vector2f(panel.toX, panel.toY));
	}
	else
	{
		mMenu.setSize(panel.width, panel.height);
		mMenu.animateTo(Vector2f(panel.fromX, panel.fromY), Vector2f(panel.toX, panel.toY), AnimateFlags::OPACITY | AnimateFlags::POSITION);
	}
}
