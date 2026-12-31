#include "guis/GuiServiceList.h"

#include "LocaleES.h"
#include "ThemeData.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "es_rust_ui_more.h"

GuiServiceList::GuiServiceList(Window* window, const std::string& title)
    : GuiSettings(window, title)
{
}

void GuiServiceList::addService(const Service& service)
{
	addServiceRow(service, mServices.empty());
	mServices.push_back(service);
}

void GuiServiceList::addServiceRow(const Service& service, bool isChosen)
{
	const auto& theme = ThemeData::getMenuTheme();
	const bool isRTL = EsLocale::isRTL();
	ComponentListRow row;
	MenuComponent::addMenuIcon(mWindow, row, service.icon);
	row.addElement(std::make_shared<TextComponent>(mWindow, service.name, theme->Text.font, theme->Text.color, isRTL ? ALIGN_RIGHT : ALIGN_LEFT), true);
	row.addElement(std::make_shared<TextComponent>(mWindow, service.state() + "  ", theme->Text.font, theme->Text.color), false);
	const auto arrow = makeArrow(mWindow);
	arrow->setFlipX(isRTL);
	row.addElement(arrow, false);
	row.makeAcceptInputHandler(service.open);
	mMenu.addRow(row, isChosen);
}

void GuiServiceList::topWindow(bool isTop)
{
	GuiSettings::topWindow(isTop);
	if (!isTop)
		return;
	const int chosen = es_service_list_kept_cursor(mMenu.getCursorIndex(), mServices.size());
	mMenu.clear();
	int index = 0;
	for (const Service& service : mServices)
		addServiceRow(service, index++ == chosen);
}
