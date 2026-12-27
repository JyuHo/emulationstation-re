#pragma once
#ifndef ES_APP_GUIS_GUI_THEME_INSTALLER_H
#define ES_APP_GUIS_GUI_THEME_INSTALLER_H

#include "ApiSystem.h"
#include "guis/GuiInstallerPage.h"

class GuiThemeInstaller : public GuiInstallerPage
{
  public:
	GuiThemeInstaller(Window* window);

  protected:
	void download() override;
	void readInstalled() override;
	std::vector<InstallerItem> getItems(int tab) override;
	std::string getEmptyText() override;
	void open(int tab, const InstallerItem& item) override;
	bool isMine(int contentType) override;
	void onInstalled(const std::string& name) override;

  private:
	const BatoceraTheme* find(const std::string& name) const;
	void remove(const std::string& name);

	std::vector<BatoceraTheme> mThemes;
};

#endif   // ES_APP_GUIS_GUI_THEME_INSTALLER_H
