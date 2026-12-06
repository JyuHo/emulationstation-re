#include "guis/GuiGameOptions.h"

#include "LocaleES.h"
#include "ThemeData.h"
#include "math/Misc.h"
#include "renderers/Renderer.h"

void GuiGameOptions::setupSize()
{
	if (Renderer::ScreenSettings::fullScreenMenus())
	{
		mMenu.addButton(_("BACK"), _("go back"), [this]
		    { close(); });

		mMenu.setMaxHeight(Renderer::getScreenHeight() * 0.85f);
		setSize((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
		mMenu.animateTo(Vector2f((Renderer::getScreenWidth() - mMenu.getSize().x()) / 2, (Renderer::getScreenHeight() - mMenu.getSize().y()) / 2));
	}
	else
	{
		float w = Math::min(Renderer::getScreenWidth() * 0.5, ThemeData::getMenuTheme()->Text.font->sizeText("S").x() * 33.0f);
		w = Math::max(w, Renderer::getScreenWidth() / 3.0f);

		mMenu.setSize(w, Renderer::getScreenHeight() + 2);
		mMenu.animateTo(
		    Vector2f(Renderer::getScreenWidth(), -1),
		    Vector2f(Renderer::getScreenWidth() - w - 1, -1), AnimateFlags::OPACITY | AnimateFlags::POSITION);
	}
}
