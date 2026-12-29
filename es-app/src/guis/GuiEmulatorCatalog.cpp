#include "guis/GuiEmulatorCatalog.h"
#include "guis/EmulatorCatalogRows.h"

#include "LocaleES.h"
#include "Window.h"
#include "catalog/CatalogInstaller.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"

#include <utility>

using namespace catalog;

namespace
{
	struct LoadResult
	{
		std::optional<Catalog> catalog;
		Installed installed;
		std::string error;
	};
}   // namespace

GuiEmulatorCatalog::GuiEmulatorCatalog(Window* window)
    : GuiInstallerPage(window, EsInstallKind::Program, _("EMULATOR CATALOG"), _("SELECT EMULATORS AND CORES TO INSTALL/REMOVE"), { _("STANDALONE EMULATORS"), _("RETROARCH CORES") })
{
}

bool GuiEmulatorCatalog::isMine(int contentType)
{
	return contentType >= ContentInstaller::CONTENT_EMULATOR_INSTALL && contentType <= ContentInstaller::CONTENT_EMULATOR_ERASE;
}

void GuiEmulatorCatalog::download()
{
	mWindow->pushGui(new GuiLoading<LoadResult>(
	    mWindow, _("PLEASE WAIT"), [](auto /*gui*/)
	    {
		    LoadResult result;
		    result.catalog = CatalogInstaller::fetchCatalog(&result.error);
		    result.installed = CatalogInstaller::loadInstalled();
		    return result; },
	    [this](LoadResult result)
	    {
		    mCatalog = std::move(result.catalog);
		    mInstalled = std::move(result.installed);
		    mError = std::move(result.error);
		    showItems();
	    }));
}

void GuiEmulatorCatalog::readInstalled()
{
	mInstalled = CatalogInstaller::loadInstalled();
}

std::string GuiEmulatorCatalog::getEmptyText()
{
	return mCatalog ? _("No items") : _("Cannot load the catalog") + std::string(": ") + mError;
}

void GuiEmulatorCatalog::say(const std::string& name, const std::string& text)
{
	mWindow->pushGui(new GuiMsgBox(mWindow, name + "\n\n" + text, _("OK")));
}
