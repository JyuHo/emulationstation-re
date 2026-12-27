#include "guis/GuiCollectionSystemsOptions.h"

#include "LocaleES.h"

GuiCollectionSystemsOptions::GuiCollectionSystemsOptions(Window* window)
    : GuiSettings(window, _("GAME COLLECTION SETTINGS"))
{
	addGroup(_("COLLECTIONS TO DISPLAY"));
	addSystemsDisplayed();
	addAutomaticCollections();
	addCustomCollections();
	addGroupedSystems();
	addCollectionCreation();
	addPart(EsSettingsPart::Collections, { .open = [this](EsRowAction)
	                                         { addStartSystem(); } });
	addSaveFunc([this]
	    { saveCollections(); });
	onFinalize([this]
	    { reload(); });
}
