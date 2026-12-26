// What a menu is made of: its components are measured here, and Rust says how much room they get
// (rust/es-utils/src/menu_widget.rs).
#include "components/MenuComponent.h"

#include "ThemeData.h"
#include "components/MenuScreen.h"

EsComponent* MenuComponent::rustMenu() const
{
	EsMenuParts parts = {};
	parts.screen = menuScreen();
	parts.isFullScreen = Renderer::ScreenSettings::fullScreenMenus();   // GPI
	parts.letters = mTitle->getFont()->getLetterHeight();
	parts.text = ThemeData::getMenuTheme()->Text.font->getHeight();

	parts.hasSubtitle = mSubtitle != nullptr;
	if (parts.hasSubtitle)
		parts.subtitle = mSubtitle->getSize().y();

	parts.hasTabs = mTabs != nullptr && mTabs->size() != 0;
	if (parts.hasTabs)
		parts.tabs = mTabs->getSize().y();

	parts.hasButtons = mButtonGrid != nullptr;
	if (parts.hasButtons)
		parts.buttons = mButtonGrid->getSize().y();

	es_menu_set_parts(state(), &parts);
	return state();
}

float MenuComponent::getButtonGridHeight() const
{
	return es_menu_rows(rustMenu()).buttons;
}

float MenuComponent::getTitleHeight() const
{
	return es_menu_rows(rustMenu()).title;
}
