#pragma once
#ifndef ES_APP_GUIS_GUI_EMULATOR_CATALOG_H
#define ES_APP_GUIS_GUI_EMULATOR_CATALOG_H

// Emulator catalog: installs standalone emulators and RetroArch cores from the catalog of
// the es-re-catalog repository. Same layout as the theme downloader, with one tab per kind.
// The list is rebuilt when the tab changes or after an install, while the catalog itself is
// only downloaded again when the user asks for a refresh.

#include "catalog/EmulatorCatalog.h"
#include "guis/GuiInstallerPage.h"

#include <optional>

class GuiEmulatorCatalog : public GuiInstallerPage
{
  public:
	GuiEmulatorCatalog(Window* window);

  protected:
	void download() override;
	void readInstalled() override;
	std::vector<InstallerItem> getItems(int tab) override;
	std::string getEmptyText() override;
	void open(int tab, const InstallerItem& item) override;
	bool isMine(int contentType) override;

  private:
	InstallerItem itemOf(const catalog::Emulator& emulator) const;
	InstallerItem itemOf(const catalog::Core& core) const;
	void openEmulator(const catalog::Emulator& emulator);
	void removeEmulator(const std::string& id, const std::string& name);
	void openCore(const catalog::Core& core);
	void say(const std::string& name, const std::string& text);

	std::optional<catalog::Catalog> mCatalog;
	catalog::Installed mInstalled;
	std::string mError;
};

#endif   // ES_APP_GUIS_GUI_EMULATOR_CATALOG_H
