#include "guis/GuiEmulatorCatalog.h"
#include "guis/EmulatorCatalogRows.h"

#include "LocaleES.h"
#include "Window.h"
#include "catalog/CatalogInstaller.h"
#include "guis/GuiMsgBox.h"
#include "guis/InstallerChoices.h"

using namespace catalog;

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
	    {
		    if (choice == EsInstallChoice::Remove)
			    removeEmulator(id, name);
		    else
			    enqueue(ContentInstaller::CONTENT_EMULATOR_INSTALL, id, name); });

	// The player chose LATER, or refused: it cannot start
	if (CatalogInstaller::lacksVisualCpp(emulator.id))
		ContentInstaller::offerVisualCpp(mWindow);
}

// Asks first when the emulator wrote files of its own in its folder: they can be the saves of the player
void GuiEmulatorCatalog::removeEmulator(const std::string& id, const std::string& name)
{
	const auto remove = [this, id, name](ContentInstaller::ContentType type)
	{ return [this, id, name, type]
	  { enqueue(type, id, name); }; };
	if (!CatalogInstaller::hasOwnFiles(id))
		return remove(ContentInstaller::CONTENT_EMULATOR_UNINSTALL)();

	const std::string text = name + "\n\n" + _("This emulator keeps settings, and maybe saves, in its folder. Keep them for the next time you install it?");
	mWindow->pushGui(new GuiMsgBox(mWindow, text, _("KEEP"), remove(ContentInstaller::CONTENT_EMULATOR_UNINSTALL),
	    _("DELETE ALL"), remove(ContentInstaller::CONTENT_EMULATOR_ERASE), _("CANCEL"), nullptr));
}

void GuiEmulatorCatalog::openCore(const Core& core)
{
	const auto state = CatalogInstaller::state(core, mInstalled);
	if (state == State::System)
		return say(core.name, _("This core is installed by your distribution. Update or remove it with your package manager."));

	showInstallerChoices(mWindow, core.name, core.id + "_libretro  " + core.version, GuiEmulatorCatalogDetail::shown(state), false, [this, id = core.id, name = core.name](EsInstallChoice choice)
	    { enqueue(choice == EsInstallChoice::Remove ? ContentInstaller::CONTENT_CORE_UNINSTALL : ContentInstaller::CONTENT_CORE_INSTALL, id, name); });
}
