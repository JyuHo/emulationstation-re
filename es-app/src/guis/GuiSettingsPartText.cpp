// The rows of a page of the settings that are described in Rust, and whose value is a text to type or a folder.
#include "guis/GuiSettings.h"

#include "Settings.h"
#include "ThemeData.h"
#include "Window.h"
#include "es_rust_ui_finish.h"
#include "guis/GuiFileBrowser.h"
#include "guis/SettingsRow.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

namespace
{
	using Accept = std::function<void(const std::string&)>;

	void openEditor(Window* window, bool isFolder, const std::string& label, const std::string& value, const Accept& accept)
	{
		const EsTextEditorKind editor = es_text_editor_kind(false, isFolder, !isFolder && Settings::getInstance()->getBool("UseOSK"));
		if (editor == EsTextEditorKind::FileBrowser)
			window->pushGui(new GuiFileBrowser(window, Utils::FileSystem::getParent(value), value, GuiFileBrowser::DIRECTORY, accept, label));
		else if (editor == EsTextEditorKind::OnScreenKeyboard)
			window->pushGui(new GuiTextEditPopupKeyboard(window, label, value, accept, false));
		else
			window->pushGui(new GuiTextEditPopup(window, label, value, accept, false));
	}
}   // namespace

void GuiSettings::addTextRow(const EsSettingsRow& description)
{
	const auto theme = ThemeData::getMenuTheme();
	const std::string label = settingsRowText(description.label);
	const std::string key = Utils::RustText::text(description.key);
	ComponentListRow row;

	auto title = std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(label), theme->Text.font, theme->Text.color);
	row.addElement(title, true);

	auto value = std::make_shared<TextComponent>(mWindow, "", theme->Text.font, theme->Text.color, ALIGN_RIGHT);
	row.addElement(value, true);

	auto spacer = std::make_shared<GuiComponent>(mWindow);
	spacer->setSize(Renderer::getScreenWidth() * 0.005f, 0);
	row.addElement(spacer, false);

	auto bracket = std::make_shared<ImageComponent>(mWindow);
	bracket->setImage(theme->Icons.arrow);
	bracket->setResize(Vector2f(0, title->getFont()->getLetterHeight()));
	row.addElement(bracket, false);

	row.makeAcceptInputHandler([window = mWindow, label, value, isFolder = description.kind == EsRowKind::Folder]
	    { openEditor(window, isFolder, label, value->getValue(), [value](const std::string& text)
		      { value->setValue(text); }); });

	value->setValue(Settings::getInstance()->getString(key));
	mMenu.addRow(row);
	addSaveFunc([value, key]
	    { Settings::getInstance()->setString(key, value->getValue()); });
}
