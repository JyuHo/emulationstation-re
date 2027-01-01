#include "guis/GuiThemeInstaller.h"

#include "LocaleES.h"
#include "Settings.h"
#include "Window.h"
#include "guis/GuiLoading.h"
#include "guis/InstallerChoices.h"
#include "es_rust_installer.h"
#include "es_rust_ui_texts.h"
#include "guis/InstallerTexts.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"

#include <algorithm>
#include <utility>

using Utils::RustText::view;

enum ThemeTab
{
	TAB_ALL,
	TAB_INSTALLED,
	TAB_AVAILABLE,
};

GuiThemeInstaller::GuiThemeInstaller(Window* window)
    : GuiInstallerPage(window, EsInstallKind::Theme, _("THEMES DOWNLOADER"), _("SELECT THEMES TO INSTALL/REMOVE"), { _("All"), _("Installed"), _("Available") })
{
}

void GuiThemeInstaller::download()
{
	mWindow->pushGui(new GuiLoading<std::vector<BatoceraTheme>>(
	    mWindow, _("PLEASE WAIT"), [](auto /*gui*/)
	    { return ApiSystem::getInstance()->getBatoceraThemesList(); },
	    [this](std::vector<BatoceraTheme> themes)
	    {
		    mThemes = std::move(themes);
		    showItems();
	    }));
}

void GuiThemeInstaller::readInstalled()
{
	for (auto& theme : mThemes)
		theme.isInstalled = ApiSystem::getInstance()->isThemeInstalled(theme.name, theme.url);
}

static bool isCurrent(const BatoceraTheme& theme)
{
	return es_is_current_theme(view(Settings::getInstance()->getString("ThemeSet")), view(theme.name), view(theme.url));
}

static InstallerItem itemOf(const BatoceraTheme& theme)
{
	InstallerItem item;
	item.id = theme.name;
	std::string title;
	es_installer_title(view(theme.name), &title, Utils::RustText::append);
	item.title = title;
	item.picture = theme.image;
	item.isPending = ContentInstaller::IsInQueue(ContentInstaller::CONTENT_THEME_INSTALL, theme.name) || ContentInstaller::IsInQueue(ContentInstaller::CONTENT_THEME_UNINSTALL, theme.name);

	const EsInstallTheme details = { view(theme.author), view(theme.lastUpdate), view(theme.url), theme.size, theme.upToDate, isCurrent(theme), item.isPending };
	es_theme_details(&details, &item.details, sayInstallerText);
	item.sign = Utils::RustText::text(es_installer_sign(theme.isInstalled ? EsInstallState::Installed : EsInstallState::Available, item.isPending, details.isCurrent));
	return item;
}

std::vector<InstallerItem> GuiThemeInstaller::getItems(int tab)
{
	std::vector<InstallerItem> items;
	for (const auto& theme : mThemes)
		if (es_theme_tab_shows(static_cast<uint8_t>(tab), theme.isInstalled))
			items.push_back(itemOf(theme));

	return items;
}

std::string GuiThemeInstaller::getEmptyText()
{
	return settingsRowText(es_installer_empty_label());
}

const BatoceraTheme* GuiThemeInstaller::find(const std::string& name) const
{
	const auto theme = std::find_if(mThemes.cbegin(), mThemes.cend(), [&name](const BatoceraTheme& theme)
	    { return theme.name == name; });
	return theme == mThemes.cend() ? nullptr : &*theme;
}

void GuiThemeInstaller::open(int /*tab*/, const InstallerItem& item)
{
	const auto* theme = find(item.id);
	if (theme == nullptr || theme->name.empty())
		return;

	// nothing says that a theme has something new: it can always be updated
	const auto state = es_theme_open_state(theme->isInstalled);
	showInstallerChoices(mWindow, theme->name, theme->url, state, isCurrent(*theme), [this, name = theme->name](EsInstallChoice choice)
	    {
		if (choice == EsInstallChoice::Remove)
			remove(name);
		else
			enqueue(ContentInstaller::CONTENT_THEME_INSTALL, name, name); });
}

void GuiThemeInstaller::remove(const std::string& name)
{
	// it reads the list of the themes again
	using Status = std::pair<std::string, int>;
	mWindow->pushGui(new GuiLoading<Status>(
	    mWindow, _("PLEASE WAIT"), [name](auto /*gui*/)
	    { return ApiSystem::getInstance()->uninstallBatoceraTheme(name); },
	    [this, name](Status status)
	    {
		    std::string text;
		    es_theme_remove_text(view(name), view(status.first), status.second, &text, sayInstallerText);
		    mWindow->displayNotificationMessage(_U("\uF019 ") + text);
		    refresh();
	    }));
}

bool GuiThemeInstaller::isMine(int contentType)
{
	return contentType == ContentInstaller::CONTENT_THEME_INSTALL || contentType == ContentInstaller::CONTENT_THEME_UNINSTALL;
}

// The theme that is used changed: everything is made again, and this page goes away
void GuiThemeInstaller::onInstalled(const std::string& name)
{
	const auto* theme = find(name);
	if (theme == nullptr || !isCurrent(*theme))
		return;

	Window* window = mWindow;
	window->postToUiThread([window]
	    {
		auto viewController = ViewController::get();
		while (GuiComponent* gui = window->peekGui())
		{
			window->removeGui(gui);
			if (gui != viewController)
				delete gui;
		}
		viewController->reloadAllGames(window); });
}
