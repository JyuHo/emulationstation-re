#pragma once
#ifndef ES_APP_GUIS_GUI_INSTALLER_PAGE_H
#define ES_APP_GUIS_GUI_INSTALLER_PAGE_H

#include "ContentInstaller.h"
#include "GuiComponent.h"
#include "components/ComponentGrid.h"
#include "components/ComponentList.h"
#include "components/ComponentTab.h"
#include "components/NinePatchComponent.h"
#include "components/TextComponent.h"
#include "guis/InstallerRow.h"

#include <string>
#include <vector>

// What the page of the themes and the one of the emulators do the same way: a title, tabs, a list and a button. The
// list is made again when the tab changes and when something is installed or removed. What the rows say is in Rust:
// rust/es-utils/src/installer_rows.rs
class GuiInstallerPage : public GuiComponent, IContentInstalledNotify
{
  public:
	~GuiInstallerPage() override;

	bool input(InputConfig* config, Input input) override;
	void update(int deltaTime) override;
	std::vector<HelpPrompt> getHelpPrompts() override;
	void onSizeChanged() override;
	void OnContentInstalled(int contentType, std::string contentName, bool success) override;   // from the thread of the downloads

  protected:
	GuiInstallerPage(Window* window, EsInstallKind kind, const std::string& title, const std::string& subtitle, const std::vector<std::string>& tabs);

	virtual void download() = 0;        // what can be installed, then calls showItems
	virtual void readInstalled() = 0;   // what is installed on this computer
	virtual std::vector<InstallerItem> getItems(int tab) = 0;
	virtual std::string getEmptyText() = 0;
	virtual void open(int tab, const InstallerItem& item) = 0;
	virtual bool isMine(int contentType) = 0;
	virtual void onInstalled(const std::string& name) {}

	void showItems();
	void refresh()
	{
		mReload = Reload::Installed;
	}
	void enqueue(ContentInstaller::ContentType type, const std::string& id, const std::string& name);

  private:
	enum class Reload
	{
		None,
		All,
		Installed,
		List,   // only the tab changed
	};

	void addTitles(const std::string& title, const std::string& subtitle);
	void addTabs(const std::vector<std::string>& tabs);
	void addList();
	void place();

	EsInstallKind mKind;
	Reload mReload;

	NinePatchComponent mBackground;
	ComponentGrid mGrid;
	std::shared_ptr<ComponentGrid> mHeaderGrid;
	std::shared_ptr<TextComponent> mTitle;
	std::shared_ptr<TextComponent> mSubtitle;
	std::shared_ptr<ComponentTab> mTabs;
	std::shared_ptr<ComponentList> mList;
	std::shared_ptr<ComponentGrid> mButtonGrid;
};

#endif   // ES_APP_GUIS_GUI_INSTALLER_PAGE_H
