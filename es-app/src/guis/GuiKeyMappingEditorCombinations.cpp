#include "guis/GuiKeyMappingEditor.h"
#include "Window.h"
#include "guis/GuiKeyMappingEditorEntry.h"
#include "guis/GuiKeyboardLayout.h"
#include "LocaleES.h"

MappingInfo GuiKeyMappingEditor::buildMappingInfo(const KeyMappingFile::KeyMapping& mapping) const
{
	// Resolve each trigger to its declared action so the row can show the same
	// icons and labels as a regular mapping.
	MappingInfo info;

	for (const auto& trigger : mapping.triggers)
	{
		for (const auto& mappingName : mMappingNames)
		{
			if (mappingName.name != trigger)
				continue;

			if (info.icon.empty())
				info.icon = mappingName.icon;
			else
				info.combination = mappingName.icon;

			if (info.dispName.empty())
				info.dispName = mappingName.dispName;
			else
				info.dispName = info.dispName + " + " + mappingName.dispName;

			if (info.name.empty())
				info.name = mappingName.name;
			else
				info.name = info.name + " + " + mappingName.name;

			break;
		}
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

		mList->addRow(row, selectedIndex > 0 && last);
	}
}
