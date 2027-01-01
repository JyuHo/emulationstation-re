#include "guis/GuiSettings.h"

#include "Settings.h"
#include "SystemConf.h"
#include "es_rust_ui_finish.h"
#include "es_rust_ui_layout.h"
#include "Window.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "utils/RustText.h"

namespace
{
	std::string shownInputText(const std::string& value, bool password, bool edited)
	{
		std::string text;
		if (edited)
			es_ui_input_text_edited(Utils::RustText::view(value), password, &text, Utils::RustText::append);
		else
			es_ui_input_text_shown(Utils::RustText::view(value), password, &text, Utils::RustText::append);
		return text;
	}

	std::string sizedInputText(const std::string& text)
	{
		std::string sized;
		es_ui_input_text_sized(Utils::RustText::view(text), &sized, Utils::RustText::append);
		return sized;
	}

	struct InputTextRow
	{
		ComponentListRow row;
		std::shared_ptr<TextComponent> ed;
	};

	InputTextRow makeInputTextRow(Window* window, const std::shared_ptr<Font>& font, unsigned int color, const std::string& arrow, const std::string& title,
	    const std::string& value, bool password)
	{
		InputTextRow result;

		auto lbl = std::make_shared<TextComponent>(window, title, font, color);
		if (EsLocale::isRTL())
			lbl->setHorizontalAlignment(Alignment::ALIGN_RIGHT);
		result.row.addElement(lbl, true);   // label

		const std::string text = shownInputText(value, password, false);
		result.ed = std::make_shared<TextComponent>(window, text, font, color, ALIGN_RIGHT);
		if (EsLocale::isRTL())
			result.ed->setHorizontalAlignment(Alignment::ALIGN_LEFT);

		// ed->setRenderBackground(true); ed->setBackgroundColor(0xFFFF00FF); // Debug only

		result.ed->setSize(font->sizeText(sizedInputText(text)).x(), 0);
		result.row.addElement(result.ed, false);

		auto spacer = std::make_shared<GuiComponent>(window);
		spacer->setSize(Renderer::getScreenWidth() * 0.005f, 0);
		result.row.addElement(spacer, false);

		auto bracket = std::make_shared<ImageComponent>(window);
		bracket->setImage(arrow);
		bracket->setResize(Vector2f(0, lbl->getFont()->getLetterHeight()));

		if (EsLocale::isRTL())
			bracket->setFlipX(true);

		result.row.addElement(bracket, false);
		return result;
	}

	void setInputTextValue(const std::shared_ptr<TextComponent>& ed, const std::shared_ptr<Font>& font, const std::string& newVal, bool password)
	{
		const std::string text = shownInputText(newVal, password, true);
		ed->setValue(text);
		ed->setSize(font->sizeText(sizedInputText(text)).x(), 0);
	}
}   // namespace

// Text rows of a settings page: both variants put the current value on the right of the label and
// open the on-screen keyboard, or the editor the caller passes, to change it.
void GuiSettings::addInputTextConfigRow(const std::string& title, const std::string& settingsID, bool password, bool storeInSettings, const std::function<void(Window*, std::string /*title*/, std::string /*value*/, const std::function<void(std::string)>& onsave)>& customEditor)
{
	const auto& theme = ThemeData::getMenuTheme();
	std::shared_ptr<Font> font = theme->Text.font;
	unsigned int color = theme->Text.color;

	std::string value = storeInSettings ? Settings::getInstance()->getString(settingsID) : SystemConf::getInstance()->get(settingsID);

	InputTextRow parts = makeInputTextRow(mWindow, font, color, theme->Icons.arrow, title, value, password);
	auto ed = parts.ed;

	// it needs a local copy for the lambdas

	auto updateVal = [this, font, ed, settingsID, password, storeInSettings](const std::string& newVal)
	{
		setInputTextValue(ed, font, newVal, password);
		mMenu.updateSize();

		if (storeInSettings)
			Settings::getInstance()->setString(settingsID, newVal);
		else
			SystemConf::getInstance()->set(settingsID, newVal);
	};   // ok callback (apply new value to ed)

	parts.row.makeAcceptInputHandler([this, title, updateVal, settingsID, storeInSettings, customEditor]
	    {
		std::string data = storeInSettings ? Settings::getInstance()->getString(settingsID) : SystemConf::getInstance()->get(settingsID);

		const EsTextEditorKind editor = es_text_editor_kind(customEditor != nullptr, false, customEditor == nullptr && Settings::getInstance()->getBool("UseOSK"));
		if (editor == EsTextEditorKind::Custom)
			customEditor(mWindow, title, data, updateVal);
		else if (editor == EsTextEditorKind::OnScreenKeyboard)
			mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, title, data, updateVal, false));
		else
			mWindow->pushGui(new GuiTextEditPopup(mWindow, title, data, updateVal, false)); });

	addRow(parts.row);
}

void GuiSettings::addInputTextRow(const std::string& title, const std::string& value, bool password, const std::function<void(Window*, std::string /*title*/, std::string /*value*/, const std::function<void(std::string)>& onsave)>& customEditor, const std::function<void(std::string)>& onsave)
{
	const auto& theme = ThemeData::getMenuTheme();
	std::shared_ptr<Font> font = theme->Text.font;
	unsigned int color = theme->Text.color;

	InputTextRow parts = makeInputTextRow(mWindow, font, color, theme->Icons.arrow, title, value, password);
	auto ed = parts.ed;

	auto updateVal = [this, font, ed, password, onsave](const std::string& newVal)
	{
		setInputTextValue(ed, font, newVal, password);
		mMenu.updateSize();

		onsave(newVal);
	};   // ok callback (apply new value to ed)

	parts.row.makeAcceptInputHandler([this, title, updateVal, customEditor, value]
	    {
		const EsTextEditorKind editor = es_text_editor_kind(customEditor != nullptr, false, customEditor == nullptr && Settings::getInstance()->getBool("UseOSK"));
		if (editor == EsTextEditorKind::Custom)
			customEditor(mWindow, title, value, updateVal);
		else if (editor == EsTextEditorKind::OnScreenKeyboard)
			mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, title, value, updateVal, false));
		else
			mWindow->pushGui(new GuiTextEditPopup(mWindow, title, value, updateVal, false)); });

	addRow(parts.row);
}
