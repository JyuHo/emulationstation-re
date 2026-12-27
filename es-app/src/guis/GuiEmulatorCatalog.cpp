#include "guis/GuiEmulatorCatalog.h"
#include "guis/EmulatorCatalogRows.h"

#include "LocaleES.h"
#include "Window.h"
#include "catalog/CatalogInstaller.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "guis/InstallerChoices.h"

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
	return contentType >= ContentInstaller::CONTENT_EMULATOR_INSTALL && contentType <= ContentInstaller::CONTENT_CORE_UNINSTALL;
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

// Only offers what applies: nothing when the package manager owns the emulator, or when no build runs here
void GuiEmulatorCatalog::openEmulator(const Emulator& emulator)
{
	const auto state = CatalogInstaller::state(emulator, mInstalled);
	const auto* build = preferredBuild(emulator, CatalogInstaller::isFlatpakAvailable());

	if (state == State::System)
		return say(emulator.name, _("This emulator is installed by your distribution. Update or remove it with your package manager."));
	if (build == nullptr && state == State::Available)
		return say(emulator.name, _("On this machine, this emulator is only available as a Flatpak. Install Flatpak with your package manager first."));

	const std::string subtitle = emulator.homepage.empty() ? GuiEmulatorCatalogDetail::ShownBuild(build).text() : emulator.homepage;
	showInstallerChoices(mWindow, emulator.name, subtitle, GuiEmulatorCatalogDetail::shown(state), false, [this, id = emulator.id, name = emulator.name](EsInstallChoice choice)
	    { enqueue(choice == EsInstallChoice::Remove ? ContentInstaller::CONTENT_EMULATOR_UNINSTALL : ContentInstaller::CONTENT_EMULATOR_INSTALL, id, name); });
}

void GuiEmulatorCatalog::openCore(const Core& core)
{
	const auto state = CatalogInstaller::state(core, mInstalled);
	if (state == State::System)
		return say(core.name, _("This core is installed by your distribution. Update or remove it with your package manager."));

	showInstallerChoices(mWindow, core.name, core.id + "_libretro  " + core.version, GuiEmulatorCatalogDetail::shown(state), false, [this, id = core.id, name = core.name](EsInstallChoice choice)
	    { enqueue(choice == EsInstallChoice::Remove ? ContentInstaller::CONTENT_CORE_UNINSTALL : ContentInstaller::CONTENT_CORE_INSTALL, id, name); });
}
