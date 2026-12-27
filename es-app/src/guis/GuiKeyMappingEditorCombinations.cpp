#include "guis/GuiKeyMappingEditor.h"
#include "Window.h"
#include "guis/GuiKeyMappingEditorEntry.h"
#include "guis/GuiKeyboardLayout.h"
#include "LocaleES.h"

#include <algorithm>

MappingInfo GuiKeyMappingEditor::buildMappingInfo(const KeyMappingFile::KeyMapping& mapping) const
{
	// The declared actions leave out the hotkey, which cannot be mapped on its own. It comes first in a combination.
	static const MappingInfo hotkey = { "hotkey", "HOTKEY", ":/help/button_hotkey.svg" };
	MappingInfo info;

	const auto add = [&info](const MappingInfo& action)
	{
		(info.icon.empty() ? info.icon : info.combination) = action.icon;
		info.dispName += (info.dispName.empty() ? "" : " + ") + action.dispName;
		info.name += (info.name.empty() ? "" : " + ") + action.name;
	};

	if (mapping.triggers.count(hotkey.name) > 0)
		add(hotkey);

	for (const auto& trigger : mapping.triggers)
	{
		const auto action = std::find_if(mMappingNames.cbegin(), mMappingNames.cend(), [&trigger](const MappingInfo& known)
		    { return known.name == trigger; });
		if (action != mMappingNames.cend())
			add(*action);
	}

	return info;
}

void GuiKeyMappingEditor::addUnknownMappingRows(bool& combinationsAdded, int selectedIndex, bool last)
{
	// Mappings with two or more triggers that are not declared in the action
	// table still need a row so the user can see and edit them.
	for (auto extraMapping : mMapping.getPlayerMappings(mPlayer))
	{
		if (extraMapping.triggers.size() < 2)
			continue;

		bool known = false;
		for (const auto& mappingName : mMappingNames)
			known |= extraMapping.triggerEquals(mappingName.name);

		if (known)
			continue;

		MappingInfo info = buildMappingInfo(extraMapping);
		if (info.dispName.empty())
			continue;

		if (!combinationsAdded && mEditable)
		{
			mList->addGroup(_("COMBINATIONS"));
			combinationsAdded = true;
		}

		ComponentListRow row;
		auto grid = std::make_shared<GuiKeyMappingEditorEntry>(mWindow, info, extraMapping);
		row.addElement(grid, true);

		if (mEditable)
		{
			auto accept = [this, info](const std::set<std::string>& target)
			{
				if (mMapping.updateMapping(mPlayer, info.name, target))
				{
					mDirty = true;
					loadList(true);
				}
			};

			row.makeAcceptInputHandler([this, extraMapping, accept]
			    {
				if (GuiKeyboardLayout::isEnabled())
				{
					std::set<std::string> tgs = extraMapping.targets;
					mWindow->pushGui(new GuiKeyboardLayout(mWindow, accept, &tgs));
				} });
		}

		mList->addRow(row, selectedIndex > 0 && last, false, info.name);
	}
}
