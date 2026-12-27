#include "guis/GuiKeyboardtopads.h"

#include "ApiSystem.h"
#include "LocaleES.h"
#include "ThemeData.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "es_rust_keyboard_pads.h"
#include "resources/Font.h"
#include "utils/RustText.h"

using Utils::RustText::text;
using Utils::RustText::view;

static std::shared_ptr<TextComponent> menuText(Window* window, const std::string& text)
{
	const auto& theme = ThemeData::getMenuTheme();
	return std::make_shared<TextComponent>(window, text, theme->Text.font, theme->Text.color);
}

void GuiKeyboardtopads::loadPlayerPage()
{
	const size_t tab = getTabIndex();
	addInputTextRow(_("JOYSTICK NAME"), text(es_pads_name(mPads.get(), tab)), false, nullptr, [this, tab](const std::string& name)
	    {
		mNeedsSave = true;
		es_pads_rename(mPads.get(), tab, view(name)); });

	es_pads_rows(mPads.get(), tab, this, [](void* page, const EsPadsButton* button)
	    { static_cast<GuiKeyboardtopads*>(page)->addButton(*button); });
}

void GuiKeyboardtopads::addButton(const EsPadsButton& button)
{
	const std::string value = text(button.value);
	const auto key = menuText(mWindow, keyOf(value));
	const auto ask = [this, value, key]
	{ askKey(value, key); };

	// ES does not know this one
	if (button.label.length == 0)
	{
		addWithLabel(value, key, false, ask);
		return;
	}

	ComponentListRow row;
	auto icon = std::make_shared<ImageComponent>(mWindow);
	icon->setIsLinear(true);
	icon->setImage(text(button.picture));
	icon->setColorShift(ThemeData::getMenuTheme()->Text.color);
	icon->setResize(0, Font::get(FONT_SIZE_MEDIUM)->getLetterHeight() * 1.25f);
	row.addElement(icon, false);

	auto spacer = std::make_shared<GuiComponent>(mWindow);
	spacer->setSize(16, 0);
	row.addElement(spacer, false);

	row.addElement(menuText(mWindow, pgettext("joystick", text(button.label).c_str())), true);
	row.addElement(key, true);
	row.makeAcceptInputHandler(ask);
	addRow(row);
}

void GuiKeyboardtopads::loadHotkeysPage()
{
	for (const auto& hotkey : ApiSystem::getInstance()->getKeyboardtopadKeyValues())
	{
		const std::string name = text(es_pads_hotkey(view(hotkey.name)).text);
		const auto key = menuText(mWindow, keyOf(hotkey.value));
		addWithLabel(name.empty() ? hotkey.value : _(name.c_str()), key, false, [this, value = hotkey.value, key]
		    { askKey(value, key); });
	}
}
