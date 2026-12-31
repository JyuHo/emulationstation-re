#include "guis/GuiKeyMappingEditor.h"
#include "guis/GuiKeyMappingEditorEntry.h"
#include "InputConfig.h"
#include "KeyboardMappingViews.h"
#include "components/OptionListComponent.h"
#include "guis/GuiKeyboardLayout.h"
#include "LocaleES.h"
#include "ThemeData.h"
#include "es_rust_ui_more.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

using Utils::RustText::text;

// The rows come from Rust (rust/es-utils/src/key_editor.rs): the buttons, the combinations, then the mouse.
void GuiKeyMappingEditor::loadList(bool restoreIndex)
{
	const int cursor = mList->getCursorIndex();
	const bool isLast = cursor == mList->size() - 1;   // the mouse stays selected: it changes how many rows there are
	mList->clear();
	mDescriptions.clear();

	struct Context
	{
		GuiKeyMappingEditor* page;
		bool hasCombinations;
	} context = { this, false };

	KeyMappingViews mappings;
	const auto player = mMapping.getPlayer(mPlayer);
	mappings.add(0, player);
	es_key_rows(mappings.get(), mEditable, &context, [](void* data, const EsKeyRow* row)
	    {
		auto* context = static_cast<Context*>(data);
		context->page->addRow(*row, context->hasCombinations); });
	addMouseRow();

	if (restoreIndex)
		mList->setCursorIndex(isLast ? mList->size() - 1 : std::min(cursor, mList->size() - 1));
	centerWindow();
}

static KeyMappingEditorSigns signsOf(const EsKeyRow& row)
{
	KeyMappingEditorSigns signs;
	for (size_t i = 0; i < row.count; i++)
	{
		const EsKeyButton& button = row.buttons[i];
		const bool isMoving = button.label.length == 0;   // its place depends on the settings
		const std::string label = isMoving ? InputConfig::buttonDisplayName(text(button.name)) : text(button.label);
		signs.label += (i == 0 ? "" : " + ") + Utils::String::toUpper(pgettext("joystick", label.c_str()));
		signs.pictures.push_back(isMoving ? InputConfig::buttonImage(text(button.name)) : text(button.picture));
	}
	return signs;
}

void GuiKeyMappingEditor::addRow(const EsKeyRow& row, bool& hasCombinations)
{
	if (es_key_starts_combinations(row.count, mEditable, hasCombinations))
	{
		mList->addGroup(_("COMBINATIONS"));
		hasCombinations = true;
	}

	KeyMappingFile::KeyMapping mapping;
	if (row.mapping >= 0)
		mapping = mMapping.getPlayer(mPlayer).mappings[row.mapping];

	const std::string buttons = text(row.name);
	mDescriptions[buttons] = mapping.description;
	ComponentListRow line;
	line.addElement(std::make_shared<GuiKeyMappingEditorEntry>(mWindow, signsOf(row), mapping), true);
	if (mEditable)
		line.makeAcceptInputHandler([this, buttons, keys = mapping.targets]
		    { chooseKeys(buttons, keys); });

	mList->addRow(line, false, false, mapping.targets.empty() ? "" : buttons);
}

void GuiKeyMappingEditor::chooseKeys(const std::string& buttons, const std::set<std::string>& keys)
{
	if (!GuiKeyboardLayout::isEnabled())
		return;

	std::set<std::string> current = keys;
	const auto accept = [this, buttons](const std::set<std::string>& chosen)
	{ follow(mMapping.setKeys(mPlayer, buttons, chosen)); };
	mWindow->pushGui(new GuiKeyboardLayout(mWindow, accept, &current));
}

void GuiKeyMappingEditor::follow(bool isChanged)
{
	if (!isChanged)
		return;

	mDirty = true;
	loadList(true);
}

// A choice when it can be changed, else a text, and only if a stick moves the mouse
void GuiKeyMappingEditor::addMouseRow()
{
	const std::string stick = mMapping.getMouseMapping(mPlayer);
	const EsKeyMouseRow mode = es_key_mouse_row(mEditable, Utils::RustText::view(stick));
	if (mode == EsKeyMouseRow::Hidden)
		return;

	mList->addGroup(_("MOUSE CURSOR"));

	const auto& theme = ThemeData::getMenuTheme();
	ComponentListRow row;
	row.addElement(std::make_shared<TextComponent>(mWindow, _("EMULATE MOUSE CURSOR"), theme->Text.font, theme->Text.color), true);

	if (mode == EsKeyMouseRow::Choice)
	{
		auto choice = std::make_shared<OptionListComponent<std::string>>(mWindow, _("EMULATE MOUSE CURSOR"));
		es_key_mouse_choices(Utils::RustText::view(stick), choice.get(), [](void* out, EsRowLabel label, EsText value, bool isChosen)
		    { static_cast<OptionListComponent<std::string>*>(out)->add(settingsRowText(label), Utils::RustText::text(value), isChosen); });
		row.addElement(choice, false);
		mList->addRow(row);
		choice->setSelectedChangedCallback([this](const std::string& name)
		    {
			if (!mMapping.setMouseMapping(mPlayer, name))
				return;

			// The list is not filled at once: it closes this choice, which still has something to do
			mDirty = true;
			mWindow->postToUiThread([this]
			    { loadList(true); }, this); });
		return;
	}

	auto name = std::make_shared<TextComponent>(mWindow, settingsRowText(es_key_mouse_text(Utils::RustText::view(stick))), theme->Text.font, theme->Text.color);
	name->setPadding(Vector4f(0, 0, Renderer::getScreenWidth() * 0.01f, 0));
	row.addElement(name, false);
	mList->addRow(row);
}
