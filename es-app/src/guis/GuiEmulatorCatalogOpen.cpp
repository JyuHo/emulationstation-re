#include "guis/GuiEmulatorCatalog.h"
#include "guis/EmulatorCatalogRows.h"

#include "LocaleES.h"
#include "Window.h"
#include "catalog/CatalogInstaller.h"
#include "guis/GuiMsgBox.h"
#include "guis/InstallerChoices.h"
#include "guis/InstallerTexts.h"
#include "utils/RustText.h"

using namespace catalog;

// Only offers what applies: nothing when the package manager owns the emulator, or when no build runs here
void GuiEmulatorCatalog::openEmulator(const Emulator& emulator)
{
	const auto state = CatalogInstaller::state(emulator, mInstalled);
	const auto* build = preferredBuild(emulator, CatalogInstaller::isFlatpakAvailable());
	const EsCatalogOpenAction action = es_catalog_emulator_open(static_cast<uint8_t>(state), build != nullptr);
	if (action != EsCatalogOpenAction::Choices)
	{
		std::string message;
		es_catalog_emulator_open_text(action, &message, sayInstallerText);
		return say(emulator.name, message);
	}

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

	std::string text;
	es_catalog_remove_question(Utils::RustText::view(name), &text, sayInstallerText);
	mWindow->pushGui(new GuiMsgBox(mWindow, text, _("KEEP"), remove(ContentInstaller::CONTENT_EMULATOR_UNINSTALL),
	    _("DELETE ALL"), remove(ContentInstaller::CONTENT_EMULATOR_ERASE), _("CANCEL"), nullptr));
}

void GuiEmulatorCatalog::openCore(const Core& core)
{
	const auto state = CatalogInstaller::state(core, mInstalled);
	const EsCatalogOpenAction action = es_catalog_core_open(static_cast<uint8_t>(state));
	if (action != EsCatalogOpenAction::Choices)
	{
		std::string message;
		es_catalog_core_open_text(action, &message, sayInstallerText);
		return say(core.name, message);
	}

	std::string subtitle;
	es_catalog_core_subtitle(Utils::RustText::view(core.id), Utils::RustText::view(core.version), &subtitle, Utils::RustText::append);
	showInstallerChoices(mWindow, core.name, subtitle, GuiEmulatorCatalogDetail::shown(state), false, [this, id = core.id, name = core.name](EsInstallChoice choice)
	    { enqueue(choice == EsInstallChoice::Remove ? ContentInstaller::CONTENT_CORE_UNINSTALL : ContentInstaller::CONTENT_CORE_INSTALL, id, name); });
}
