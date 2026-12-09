#include "guis/GuiTextEditPopupKeyboard.h"
#include "guis/GuiTextEditPopupKeyboardLayouts.h"
#include "components/ButtonComponent.h"
#include "components/ComponentGrid.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "renderers/Renderer.h"

namespace
{
	constexpr unsigned int BUTTON_LAYER_SIZE = 4;

	// A -colspan- cell extends the key on its left; a -rowspan- cell extends
	// the key above it across the next layer group.
	int columnSpan(const KeyboardLayout& layout, unsigned int group, unsigned int column)
	{
		int span = 1;
		for (unsigned int next = column + 1; next < layout[group * BUTTON_LAYER_SIZE].size(); next++)
		{
			if (std::string(layout[group * BUTTON_LAYER_SIZE][next]) == "-colspan-")
				span++;
			else
				break;
		}

		return span;
	}

	int rowSpan(const KeyboardLayout& layout, unsigned int group, unsigned int column)
	{
		int span = 1;
		for (unsigned int row = (group * BUTTON_LAYER_SIZE) + BUTTON_LAYER_SIZE; row < layout.size(); row += BUTTON_LAYER_SIZE)
		{
			if (std::string(layout[row][column]) == "-rowspan-")
				span++;
			else
				break;
		}

		return span;
	}
}   // namespace

void GuiTextEditPopupKeyboard::buildKeyboard()
{
	const std::string language = SystemConf::getInstance()->get("system.language");
	const KeyboardLayout& layout = getKeyboardLayout(language);   // a static table, whatever the language

	// One grid column per key; the four layers of each group are stacked into a
	// single visible row by the entries below.
	mKeyboardGrid = std::make_shared<ComponentGrid>(mWindow, Vector2i(layout[0].size(), layout.size() / BUTTON_LAYER_SIZE));

	for (unsigned int group = 0; group < layout.size() / BUTTON_LAYER_SIZE; group++)
		buildKeyboardRow(layout, group);

	// Add keyboard keys
	mGrid.setEntry(mKeyboardGrid, Vector2i(0, 2), true, true, Vector2i(2, 4));
}

void GuiTextEditPopupKeyboard::buildKeyboardRow(const KeyboardLayout& layout, unsigned int group)
{
	const float padding = Renderer::getScreenWidth() * 0.0052083333f;

	for (unsigned int column = 0; column < layout[group * BUTTON_LAYER_SIZE].size(); column++)
	{
		std::string key = layout[group * BUTTON_LAYER_SIZE][column];
		if (key.empty() || key == "-rowspan-" || key == "-colspan-")
			continue;

		std::string shiftedKey = layout[group * BUTTON_LAYER_SIZE + 1][column];
		std::string altedKey = layout[group * BUTTON_LAYER_SIZE + 2][column];
		std::string altedShiftedKey = layout[group * BUTTON_LAYER_SIZE + 3][column];

		normalizeKeyLabels(key, shiftedKey, altedKey, altedShiftedKey);

		auto button = createKeyboardButton(key, shiftedKey, altedKey, altedShiftedKey);
		button->setPadding(Vector4f(padding / 4.0f, padding / 4.0f, padding / 4.0f, padding / 4.0f));
		button->setRenderNonFocusedBackground(false);

		mKeyboardGrid->setEntry(button, Vector2i(column, group), true, true, Vector2i(columnSpan(layout, group, column), rowSpan(layout, group, column)));
	}
}

void GuiTextEditPopupKeyboard::normalizeKeyLabels(std::string& key, std::string& shiftedKey, std::string& altedKey, std::string& altedShiftedKey)
{
	if (key == "DEL")
	{
		key = _U("\uF177");
		shiftedKey = _U("\uF177");
		altedKey = _U("\uF177");
		altedShiftedKey = _U("\uF177");
	}
	else if (key == "OK")
	{
		key = _U("\uF058");

		// The same key inserts a newline in a multi-line field.
		if (mMultiLine)
		{
			shiftedKey = _U("\uF149");
			altedKey = _U("\uF149");
			altedShiftedKey = _U("\uF149");
		}
		else
		{
			shiftedKey = _U("\uF058");
			altedKey = _U("\uF058");
			altedShiftedKey = _U("\uF058");
		}
	}
	else if (key == "SPACE")
	{
		key = " ";
		shiftedKey = " ";
	}
	else if (key != "SHIFT" && key.length() > 1)
	{
		key = _(key.c_str());
		shiftedKey = _(shiftedKey.c_str());
		altedKey = _(altedKey.c_str());
		altedShiftedKey = _(altedShiftedKey.c_str());
	}
}

std::shared_ptr<ButtonComponent> GuiTextEditPopupKeyboard::createKeyboardButton(const std::string& key, const std::string& shiftedKey, const std::string& altedKey, const std::string& altedShiftedKey)
{
	if (key == "SHIFT")
	{
		mShiftButton = std::make_shared<ButtonComponent>(mWindow, _U("\uF176"), _("SHIFTS FOR UPPER, LOWER, AND SPECIAL"), [this]
		    { shiftKeys(); }, false);
		return mShiftButton;
	}

	if (key == "ALT")
	{
		mAltButton = std::make_shared<ButtonComponent>(mWindow, _U("\uF141"), _("ALT GR"), [this]
		    { altKeys(); }, false);
		return mAltButton;
	}

	return makeButton(key, shiftedKey, altedKey, altedShiftedKey);
}
