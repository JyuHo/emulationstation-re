#include "guis/GuiKeyMappingEditor.h"
#include "guis/GuiKeyMappingEditorEntry.h"
#include "components/OptionListComponent.h"
#include "guis/GuiKeyboardLayout.h"
#include "LocaleES.h"
#include "ThemeData.h"
#include "utils/StringUtil.h"

void GuiKeyMappingEditor::loadList(bool restoreIndex)
{
	int selectedIndex = restoreIndex ? mList->getCursorIndex() : -1;
	bool last = (selectedIndex == mList->size() - 1);
	mList->clear();

	int index = 0;
	bool combinationsAdded = false;
	std::string mouseMapping = mMapping.getMouseMapping(mPlayer);

	addMappingRows(index, combinationsAdded, mouseMapping, selectedIndex);
	addUnknownMappingRows(combinationsAdded, selectedIndex, last);
	addMouseMappingRow(selectedIndex, last, mouseMapping);

	centerWindow();
}

// Declared actions, including the hotkey combinations. The selected index and
// the combination group are tracked by loadList() across the three passes.
void GuiKeyMappingEditor::addMappingRows(int& index, bool& combinationsAdded, const std::string& mouseMapping, int selectedIndex)
{
	for (const auto& mappingName : mMappingNames)
	{
		if (!mouseMapping.empty() && Utils::String::startsWith(mappingName.name, mouseMapping))
			continue;

		ComponentListRow row;

		KeyMappingFile::KeyMapping km = mMapping.getKeyMapping(mPlayer, mappingName.name);
		if (!mEditable && km.targets.size() == 0)
			continue;

		// Declared actions come first; the hotkey combinations get their own
		// group as soon as the first one is reached.
		if (!combinationsAdded && mappingName.name.find('+') != std::string::npos && mEditable)
		{
			mList->addGroup(_("COMBINATIONS"));
			combinationsAdded = true;
			index++;
		}

		auto accept = [this, mappingName](const std::set<std::string>& target)
		{
			if (mMapping.updateMapping(mPlayer, mappingName.name, target))
			{
				mDirty = true;
				loadList(true);
			}
		};

		auto grid = std::make_shared<GuiKeyMappingEditorEntry>(mWindow, mappingName, km);
		row.addElement(grid, true);

		if (mEditable)
		{
			row.makeAcceptInputHandler([this, km, accept]
			    {
				if (GuiKeyboardLayout::isEnabled())
				{
					std::set<std::string> tgs = km.targets;
					mWindow->pushGui(new GuiKeyboardLayout(mWindow, accept, &tgs));
				} });
		}

		mList->addRow(row, index == selectedIndex, false, km.targets.size() == 0 ? "" : mappingName.name);
		index++;
	}
}

// The mouse cursor option is always last and is the only option row that does
// not map a keyboard key.
void GuiKeyMappingEditor::addMouseMappingRow(int selectedIndex, bool last, const std::string& mouseMapping)
{
	if (!mEditable && mouseMapping.empty())
		return;

	mList->addGroup(_("MOUSE CURSOR"));

	// Editable mode offers a choice list; read-only mode shows the current
	// selection as plain text.
	ComponentListRow mouseRow;
	const auto& theme = ThemeData::getMenuTheme();

	auto text = std::make_shared<TextComponent>(mWindow, _("EMULATE MOUSE CURSOR"), theme->Text.font, theme->Text.color);
	mouseRow.addElement(text, true);

	if (mEditable)
	{
		auto imageSource = std::make_shared<OptionListComponent<std::string>>(mWindow, _("EMULATE MOUSE CURSOR"));

		imageSource->addRange({ { _("NO"), "" },
		                          { _("LEFT ANALOG STICK"), "joystick1" },
		                          { _("RIGHT ANALOG STICK"), "joystick2" } },
		    mouseMapping);

		mouseRow.addElement(imageSource, false);
		mList->addRow(mouseRow, selectedIndex > 0 && last);

		imageSource->setSelectedChangedCallback([this](const std::string& name)
		    {
			if (mMapping.setMouseMapping(mPlayer, name))
			{
				// The list is not filled at once: it closes this choice, which still has something to do
				mDirty = true;
				mWindow->postToUiThread([this]
				    { loadList(true); }, this);
			} });
	}
	else
	{
		auto info = std::make_shared<TextComponent>(mWindow, mouseMapping == "joystick1" ? _("LEFT ANALOG STICK") : _("RIGHT ANALOG STICK"), theme->Text.font, theme->Text.color);
		info->setPadding(Vector4f(0, 0, Renderer::getScreenWidth() * 0.01f, 0));
		mouseRow.addElement(info, false);
		mList->addRow(mouseRow, selectedIndex > 0 && last);
	}
}
