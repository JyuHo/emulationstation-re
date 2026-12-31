#include "guis/GuiEmulatorCatalog.h"
#include "guis/EmulatorCatalogRows.h"

#include "LocaleES.h"
#include "Window.h"
#include "catalog/CatalogInstaller.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "guis/InstallerTexts.h"
#include "utils/RustText.h"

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
	return es_catalog_is_emulator_content(contentType);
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
	std::string text;
	es_catalog_empty_text(mCatalog.has_value(), Utils::RustText::view(mError), &text, sayInstallerText);
	return text;
}

void GuiEmulatorCatalog::say(const std::string& name, const std::string& text)
{
	std::string message;
	es_installer_named_message(Utils::RustText::view(name), Utils::RustText::view(text), &message, Utils::RustText::append);
	mWindow->pushGui(new GuiMsgBox(mWindow, message, _("OK")));
}
