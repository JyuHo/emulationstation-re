#include "guis/GuiMenuInternal.h"

#include "es_rust_choices.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

namespace
{
	struct EmulatorChoicesView
	{
		std::vector<std::vector<EsText>> cores;
		std::vector<EsConfigEmulatorChoice> emulators;
	};

	EmulatorChoicesView emulatorChoicesView(SystemData* system)
	{
		EmulatorChoicesView view;
		const auto& emulators = system->getEmulators();
		view.cores.resize(emulators.size());
		view.emulators.reserve(emulators.size());
		for (size_t i = 0; i < emulators.size(); ++i)
		{
			for (const auto& core : emulators[i].cores)
				view.cores[i].push_back(Utils::RustText::view(core.name));
			view.emulators.push_back({ Utils::RustText::view(emulators[i].name), { view.cores[i].data(), view.cores[i].size() } });
		}
		return view;
	}

	void addEmulatorChoice(void* out, const EsRowLabel* label, EsText value, bool isChosen)
	{
		static_cast<OptionListComponent<std::string>*>(out)->add(settingsRowText(*label), Utils::RustText::text(value), isChosen);
	}
}   // namespace

// Gamelist updates and per-system emulator/core selection.
//
// Rows are created in display order. Each save callback writes the value it owns, so a page
// stays independent from the rest of the menu.

void GuiMenuPages::openMissingBiosSettings()
{
	GuiBios::show(mWindow);
}

void GuiMenu::updateGameLists(Window* window, bool confirm)
{
	if (ThreadedScraper::isRunning())
	{
		window->pushGui(new GuiMsgBox(window, _("SCRAPER IS RUNNING. DO YOU WANT TO STOP IT?"), _("YES"), []
		    { ThreadedScraper::stop(); }, _("NO"), nullptr));

		return;
	}

	if (ThreadedHasher::isRunning())
	{
		window->pushGui(new GuiMsgBox(window, _("GAME HASHING IS RUNNING. DO YOU WANT TO STOP IT?"), _("YES"), []
		    { ThreadedHasher::stop(); }, _("NO"), nullptr));

		return;
	}

	if (!confirm)
	{
		ViewController::reloadAllGames(window, true, true);
		return;
	}

	window->pushGui(new GuiMsgBox(window, _("REALLY UPDATE GAMELISTS?"), _("YES"), [window]
	    {
			Scripting::fireEvent("update-gamelists");
			ViewController::reloadAllGames(window, true, true, true); }, _("NO"), nullptr));
}

void GuiMenuPages::openSystemEmulatorSettings(SystemData* system)
{
	const auto& theme = ThemeData::getMenuTheme();

	GuiSettings* s = new GuiSettings(mWindow, system->getFullName().c_str());

	auto emul_choice = std::make_shared<OptionListComponent<std::string>>(mWindow, _("Emulator"), false);
	auto core_choice = std::make_shared<OptionListComponent<std::string>>(mWindow, _("Core"), false);

	std::string currentEmul = system->getEmulator(false);

	const EmulatorChoicesView views = emulatorChoicesView(system);
	es_system_emulator_choices({ views.emulators.data(), views.emulators.size() }, Utils::RustText::view(currentEmul), emul_choice.get(), addEmulatorChoice);

	ComponentListRow row;
	row.addElement(std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(_("Emulator")), theme->Text.font, theme->Text.color), true);
	row.addElement(emul_choice, false);

	s->addRow(row);

	emul_choice->setSelectedChangedCallback([system, core_choice](const std::string& emulatorName)
	    {
		std::string currentCore = system->getCore(false);

		core_choice->clear();
		const EmulatorChoicesView views = emulatorChoicesView(system);
		es_system_core_choices({ views.emulators.data(), views.emulators.size() }, Utils::RustText::view(emulatorName), Utils::RustText::view(currentCore), core_choice.get(), addEmulatorChoice);
		core_choice->invalidate(); });

	row.elements.clear();
	row.addElement(std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(_("Core")), theme->Text.font, theme->Text.color), true);
	row.addElement(core_choice, false);
	s->addRow(row);

	// force change event to load core list
	emul_choice->invalidate();

	s->addSaveFunc([system, emul_choice, core_choice]
	    {
		Settings::getInstance()->setString(system->getName() + ".emulator", emul_choice->getSelected());
		Settings::getInstance()->setString(system->getName() + ".core", core_choice->getSelected()); });

	mWindow->pushGui(s);
}

void GuiMenuPages::openEmulatorSettings()
{
	GuiSettings* configuration = new GuiSettings(mWindow, _("EMULATOR SETTINGS").c_str());

	Window* window = mWindow;

	// For each activated system
	for (auto system : SystemData::sSystemVector)
	{
		const auto& emulators = system->getEmulators();
		const size_t firstCores = emulators.empty() ? 0 : emulators.cbegin()->cores.size();
		if (!es_emulator_settings_shown(system->isCollection(), emulators.size(), firstCores))
			continue;

		configuration->addEntry(system->getFullName(), true, [this, system]
		    { openSystemEmulatorSettings(system); });
	}

	window->pushGui(configuration);
}
