#include "guis/GuiSettings.h"

#include "Settings.h"
#include "SystemConf.h"
#include "es_rust_ui_finish.h"
#include "Window.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"

// Text rows of a settings page: both variants put the current value on the right of the label and
// open the on-screen keyboard, or the editor the caller passes, to change it.
void GuiSettings::addInputTextConfigRow(const std::string& title, const std::string& settingsID, bool password, bool storeInSettings, const std::function<void(Window*, std::string /*title*/, std::string /*value*/, const std::function<void(std::string)>& onsave)>& customEditor)
{
	const auto& theme = ThemeData::getMenuTheme();
	std::shared_ptr<Font> font = theme->Text.font;
	unsigned int color = theme->Text.color;

	// LABEL
	Window* window = mWindow;
	ComponentListRow row;

	auto lbl = std::make_shared<TextComponent>(window, title, font, color);
	if (EsLocale::isRTL())
		lbl->setHorizontalAlignment(Alignment::ALIGN_RIGHT);

	row.addElement(lbl, true);   // label

	std::string value = storeInSettings ? Settings::getInstance()->getString(settingsID) : SystemConf::getInstance()->get(settingsID);

	std::string text = ((password && value != "") ? "*********" : value);
	std::shared_ptr<TextComponent> ed = std::make_shared<TextComponent>(window, text, font, color, ALIGN_RIGHT);
	if (EsLocale::isRTL())
		ed->setHorizontalAlignment(Alignment::ALIGN_LEFT);

	// ed->setRenderBackground(true); ed->setBackgroundColor(0xFFFF00FF); // Debug only

	ed->setSize(font->sizeText(text + "  ").x(), 0);
	row.addElement(ed, false);

	auto spacer = std::make_shared<GuiComponent>(mWindow);
	spacer->setSize(Renderer::getScreenWidth() * 0.005f, 0);
	row.addElement(spacer, false);

	auto bracket = std::make_shared<ImageComponent>(mWindow);
	bracket->setImage(theme->Icons.arrow);
	bracket->setResize(Vector2f(0, lbl->getFont()->getLetterHeight()));

	if (EsLocale::isRTL())
		bracket->setFlipX(true);

	row.addElement(bracket, false);

	// it needs a local copy for the lambdas

	auto updateVal = [this, font, ed, settingsID, password, storeInSettings](const std::string& newVal)
	{
		if (!password)
		{
			ed->setValue(newVal);
			ed->setSize(font->sizeText(newVal + "  ").x(), 0);

			mMenu.updateSize();
		}
		else
		{
			ed->setValue("*********");
			ed->setSize(font->sizeText("*********  ").x(), 0);
			mMenu.updateSize();
		}

		if (storeInSettings)
			Settings::getInstance()->setString(settingsID, newVal);
		else
			SystemConf::getInstance()->set(settingsID, newVal);
	};   // ok callback (apply new value to ed)

	row.makeAcceptInputHandler([this, title, updateVal, settingsID, storeInSettings, customEditor]
	    {
		std::string data = storeInSettings ? Settings::getInstance()->getString(settingsID) : SystemConf::getInstance()->get(settingsID);

		const EsTextEditorKind editor = es_text_editor_kind(customEditor != nullptr, false, customEditor == nullptr && Settings::getInstance()->getBool("UseOSK"));
		if (editor == EsTextEditorKind::Custom)
			customEditor(mWindow, title, data, updateVal);
		else if (editor == EsTextEditorKind::OnScreenKeyboard)
			mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, title, data, updateVal, false));
		else
			mWindow->pushGui(new GuiTextEditPopup(mWindow, title, data, updateVal, false)); });

	addRow(row);
}

void GuiSettings::addInputTextRow(const std::string& title, const std::string& value, bool password, const std::function<void(Window*, std::string /*title*/, std::string /*value*/, const std::function<void(std::string)>& onsave)>& customEditor, const std::function<void(std::string)>& onsave)
{
	const auto& theme = ThemeData::getMenuTheme();
	std::shared_ptr<Font> font = theme->Text.font;
	unsigned int color = theme->Text.color;

	// LABEL
	Window* window = mWindow;
	ComponentListRow row;

	auto lbl = std::make_shared<TextComponent>(window, title, font, color);
	if (EsLocale::isRTL())
		lbl->setHorizontalAlignment(Alignment::ALIGN_RIGHT);

	row.addElement(lbl, true);   // label

	std::string text = ((password && value != "") ? "*********" : value);
	std::shared_ptr<TextComponent> ed = std::make_shared<TextComponent>(window, text, font, color, ALIGN_RIGHT);
	if (EsLocale::isRTL())
		ed->setHorizontalAlignment(Alignment::ALIGN_LEFT);

	// ed->setRenderBackground(true); ed->setBackgroundColor(0xFFFF00FF); // Debug only

	ed->setSize(font->sizeText(text + "  ").x(), 0);
	row.addElement(ed, false);

	auto spacer = std::make_shared<GuiComponent>(mWindow);
	spacer->setSize(Renderer::getScreenWidth() * 0.005f, 0);
	row.addElement(spacer, false);

	auto bracket = std::make_shared<ImageComponent>(mWindow);
	bracket->setImage(theme->Icons.arrow);
	bracket->setResize(Vector2f(0, lbl->getFont()->getLetterHeight()));

	if (EsLocale::isRTL())
		bracket->setFlipX(true);

	row.addElement(bracket, false);

	auto updateVal = [this, font, ed, password, onsave](const std::string& newVal)
	{
		if (!password)
		{
			ed->setValue(newVal);
			ed->setSize(font->sizeText(newVal + "  ").x(), 0);

			mMenu.updateSize();
		}
		else
		{
			ed->setValue("*********");
			ed->setSize(font->sizeText("*********  ").x(), 0);
			mMenu.updateSize();
		}

		onsave(newVal);
	};   // ok callback (apply new value to ed)

	row.makeAcceptInputHandler([this, title, updateVal, customEditor, value]
	    {
		const EsTextEditorKind editor = es_text_editor_kind(customEditor != nullptr, false, customEditor == nullptr && Settings::getInstance()->getBool("UseOSK"));
		if (editor == EsTextEditorKind::Custom)
			customEditor(mWindow, title, value, updateVal);
		else if (editor == EsTextEditorKind::OnScreenKeyboard)
			mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, title, value, updateVal, false));
		else
			mWindow->pushGui(new GuiTextEditPopup(mWindow, title, value, updateVal, false)); });

	addRow(row);
}
