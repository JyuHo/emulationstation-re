// DEFAULT VERSION row of a parent / clone group. Adapted from batocera-emulationstation 874d7925a.
#include "guis/GuiGameOptions.h"

#include "components/ImageComponent.h"
#include "components/MultiLineMenuEntry.h"
#include "GameVersions.h"
#include "LocaleES.h"
#include "ThemeData.h"
#include "views/ViewController.h"

// Choosing a version makes it the default one: launched by a single press, and edited by these options
void GuiGameOptions::setupVersionsSection()
{
	// Only for a game with other versions; the options are opened on the group's default version
	FileData* source = mGame->getSourceFileData();
	auto versions = GameVersions::versionsOf(source);
	if (versions.size() < 2)
		return;

	// The popup lists the versions, the default one first, with their badges

	auto list = std::make_shared<OptionListComponent<FileData*>>(mWindow, _("DEFAULT VERSION"), false);
	for (auto version : versions)
		list->addEx(GameVersions::label(version), GameVersions::badges(version), version, version == source, false, false);

	auto entry = std::make_shared<MultiLineMenuEntry>(mWindow, _("DEFAULT VERSION"), GameVersions::label(source), true);
	list->setSelectedChangedCallback([this, entry, source](FileData* selected)
	    {
		entry->setDescription(GameVersions::label(selected));
		source->setDefaultVersion(selected);
		ViewController::get()->onDefaultVersionChanged(selected);

		// The options follow the default version. Reopened once the list popup is done, as closing deletes the list.
		if (selected != source)
		{
			Window* window = mWindow;
			window->postToUiThread([this, window, selected]
			    {
				close();
				window->pushGui(new GuiGameOptions(window, selected)); }, this);
		} });

	// The row shows the current default version, and opens the popup like an option list row
	auto bracket = std::make_shared<ImageComponent>(mWindow);
	bracket->setImage(ThemeData::getMenuTheme()->Icons.arrow);
	bracket->setResize(Vector2f(0, ThemeData::getMenuTheme()->Text.font->getLetterHeight()));

	ComponentListRow row;
	row.addElement(entry, true);
	row.addElement(bracket, false);
	row.makeAcceptInputHandler([list]
	    { list->openPopup(); });
	mMenu.addRow(row);
}
