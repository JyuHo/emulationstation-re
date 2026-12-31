// Quit and quick access menu. Rust chooses the entries (rust/es-utils/src/option_menus/quit.rs).
//
// The quick access variant adds screensaver, manual and music controls before the usual exit
// actions. Rust gives the question of the ones that can lose something.
#include "guis/GuiMenuInternal.h"

#include "es_rust_option_menus.h"
#include "es_rust_ui_finish.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

namespace
{
	struct QuitMenu
	{
		Window* window;
		GuiSettings* page;
	};

	uint32_t quitFacts(bool isQuick)
	{
		const auto hasScript = [](ApiSystem::ScriptId script)
		{ return ApiSystem::getInstance()->isScriptingSupported(script); };
		const bool songPlaying = isQuick && AudioManager::getInstance()->isSongPlaying();
		const bool songNamed = songPlaying && !AudioManager::getInstance()->getSongName().empty();
		const bool pdfScript = isQuick && hasScript(ApiSystem::PDFEXTRACTION);
		const bool manualExists = pdfScript && Utils::FileSystem::exists(Paths::getUserManualPath());
		const bool canExit = Settings::getInstance()->getBool("ShowExit");
		const bool canSuspend = hasScript(ApiSystem::SUSPEND);
		return es_quit_facts(isQuick, songPlaying, songNamed, pdfScript, manualExists, canExit, canSuspend);
	}

	void openScreenSaver(const QuitMenu& menu)
	{
		menu.window->postToUiThread([window = menu.window]
		    {
			window->startScreenSaver();
			window->renderScreenSaver(); });
		delete menu.page;
	}

	void openUserManual(const QuitMenu& menu)
	{
		GuiImageViewer::showPdf(menu.window, Paths::getUserManualPath());
		delete menu.page;
	}

	void suspend(const QuitMenu& menu)
	{
		menu.page->close();
		ApiSystem::getInstance()->suspend();
	}

	void follow(const QuitMenu& menu, EsMenuAction action)
	{
		using Utils::Platform::QuitMode;
		static const std::map<EsMenuAction, void (*)(const QuitMenu& menu)> PAGES = {
			{ EsMenuAction::Screensaver, openScreenSaver },
			{ EsMenuAction::UserManual, openUserManual },
			{ EsMenuAction::Suspend, suspend },
		};
		static const std::map<EsMenuAction, QuitMode> MODES = {
			{ EsMenuAction::Restart, QuitMode::RESTART },
			{ EsMenuAction::Exit, QuitMode::QUIT },
			{ EsMenuAction::Reboot, QuitMode::REBOOT },
			{ EsMenuAction::Shutdown, QuitMode::SHUTDOWN },
			{ EsMenuAction::FastShutdown, QuitMode::FAST_SHUTDOWN },
		};

		if (const auto page = PAGES.find(action); page != PAGES.cend())
			page->second(menu);
		else
			Utils::Platform::quitES(MODES.at(action));
	}

	// A copy of the menu for the callbacks: the page can be deleted by the action
	void addQuitEntry(const QuitMenu& menu, const EsMenuEntry& entry)
	{
		const std::string label = settingsRowText(entry.label);
		const std::string about = settingsRowText(entry.about);
		const std::string icon = Utils::RustText::text(entry.icon);
		const auto accept = [menu, action = entry.action, question = settingsRowText(entry.question)]
		{
			if (question.empty())
				return follow(QuitMenu(menu), action);
			menu.window->pushGui(new GuiMsgBox(menu.window, question, _("YES"), [menu, action]
			    { follow(QuitMenu(menu), action); }, _("NO"), nullptr));
		};

		if (entry.kind == EsMenuEntryKind::Group)
			menu.page->addGroup(label);
		else if (about.empty())
			menu.page->addEntry(label, false, accept, icon, entry.action == EsMenuAction::Screensaver);   // its key would close it at once
		else
			menu.page->addWithDescription(label, about, nullptr, accept, icon);
	}
}   // namespace

void GuiMenu::openQuitMenu_static(Window* window, bool quickAccessMenu, bool animate)
{
	auto s = new GuiSettings(window, (quickAccessMenu ? _("QUICK ACCESS") : _("QUIT")).c_str());
	s->setCloseButton("select");

	QuitMenu menu{ window, s };
	es_option_menu(EsOptionMenu::Quit, quitFacts(quickAccessMenu), &menu, [](void* context, const EsMenuEntry* entry)
	    {
		const auto& menu = *static_cast<QuitMenu*>(context);
		if (entry->kind == EsMenuEntryKind::Own)
			addSongEntries(menu.window, menu.page);
		else
			addQuitEntry(menu, *entry); });

	if (quickAccessMenu && animate)
		s->getMenu().animateTo(Vector2f((Renderer::getScreenWidth() - s->getMenu().getSize().x()) / 2, (Renderer::getScreenHeight() - s->getMenu().getSize().y()) / 2));
	else if (quickAccessMenu)
		s->getMenu().setPosition((Renderer::getScreenWidth() - s->getMenu().getSize().x()) / 2, (Renderer::getScreenHeight() - s->getMenu().getSize().y()) / 2);

	window->pushGui(s);
}
