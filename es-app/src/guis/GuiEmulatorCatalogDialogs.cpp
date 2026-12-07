// Dialogs of the emulator catalog: the details of one emulator or core, and the install, update
// and remove actions that queue the work in ContentInstaller.
#include "guis/GuiEmulatorCatalog.h"
#include "guis/GuiEmulatorCatalogInternal.h"

#include "LocaleES.h"
#include "Window.h"
#include "catalog/CatalogInstaller.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiSettings.h"

#include <cstdio>
#include <string>

using namespace catalog;
using GuiEmulatorCatalogDetail::buildText;

#define ICON_DOWNLOAD _U(" ")

void GuiEmulatorCatalog::enqueue(ContentInstaller::ContentType type, const std::string& id, const std::string& name)
{
	char text[1024];
	snprintf(text, sizeof(text), _("'%s' ADDED TO DOWNLOAD QUEUE").c_str(), name.c_str());
	mWindow->displayNotificationMessage(ICON_DOWNLOAD + std::string(text));

	ContentInstaller::Enqueue(mWindow, type, id);
	mReload = RELOAD_LIST;
}

// The dialog only offers what applies to the state: install or update when a build exists, remove
// when the catalog owns the installation, and an explanation when the system package manager owns it.
void GuiEmulatorCatalog::showEmulator(const catalog::Emulator& emulator)
{
	auto state = CatalogInstaller::state(emulator, mInstalled);
	auto build = preferredBuild(emulator, CatalogInstaller::isFlatpakAvailable());

	if (state == State::System)
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, emulator.name + "\n\n" + _("This emulator is installed by your distribution. Update or remove it with your package manager."), _("OK")));
		return;
	}

	if (build == nullptr && state == State::Available)
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, emulator.name + "\n\n" + _("On this machine, this emulator is only available as a Flatpak. Install Flatpak with your package manager first."), _("OK")));
		return;
	}

	auto msgBox = new GuiSettings(mWindow, emulator.name);
	msgBox->setSubTitle(emulator.homepage.empty() ? buildText(build) : emulator.homepage);
	msgBox->setTag("popup");

	std::string id = emulator.id;
	std::string name = emulator.name;

	if (state == State::Available || state == State::UpdateAvailable)
	{
		msgBox->addEntry(ICON_DOWNLOAD + (state == State::Available ? _("INSTALL") : _("UPDATE")), false, [this, msgBox, id, name]
		    {
			enqueue(ContentInstaller::CONTENT_EMULATOR_INSTALL, id, name);
			msgBox->close(); });
	}

	if (state == State::Installed || state == State::UpdateAvailable)
	{
		msgBox->addEntry(_U(" ") + _("REMOVE"), false, [this, msgBox, id, name]
		    {
			enqueue(ContentInstaller::CONTENT_EMULATOR_UNINSTALL, id, name);
			msgBox->close(); });
	}

	mWindow->pushGui(msgBox);
}

void GuiEmulatorCatalog::showCore(const catalog::Core& core)
{
	auto state = CatalogInstaller::state(core, mInstalled);

	if (state == State::System)
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, core.name + "\n\n" + _("This core is installed by your distribution. Update or remove it with your package manager."), _("OK")));
		return;
	}

	auto msgBox = new GuiSettings(mWindow, core.name);
	msgBox->setSubTitle(core.id + "_libretro  " + core.version);
	msgBox->setTag("popup");

	std::string id = core.id;
	std::string name = core.name;

	if (state == State::Available || state == State::UpdateAvailable)
	{
		msgBox->addEntry(ICON_DOWNLOAD + (state == State::Available ? _("INSTALL") : _("UPDATE")), false, [this, msgBox, id, name]
		    {
			enqueue(ContentInstaller::CONTENT_CORE_INSTALL, id, name);
			msgBox->close(); });
	}

	if (state == State::Installed || state == State::UpdateAvailable)
	{
		msgBox->addEntry(_U(" ") + _("REMOVE"), false, [this, msgBox, id, name]
		    {
			enqueue(ContentInstaller::CONTENT_CORE_UNINSTALL, id, name);
			msgBox->close(); });
	}

	mWindow->pushGui(msgBox);
}
