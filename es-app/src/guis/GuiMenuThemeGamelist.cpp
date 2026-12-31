// Per-system gamelist display and icon options. Rust describes them (rust/es-utils/src/theme_page.rs): the value is stored
// per system, with the value for all of them shown in the description.
#include "guis/GuiMenuInternal.h"

#include "es_rust.h"
#include "es_rust_ui_finish.h"
#include "guis/SettingsRow.h"
#include "utils/RustTexts.h"

namespace
{
	using Choices = OptionListComponent<std::string>;

	std::string commonValue(const EsListOption& option)
	{
		const std::string key = Utils::RustText::text(option.key);
		const auto settings = Settings::getInstance();
		if (option.common == EsCommonValue::Switch)
			return settings->getBool(key) ? "1" : "0";
		return option.common == EsCommonValue::Number ? std::to_string(settings->getInt(key)) : settings->getString(key);
	}

	std::string defaultText(size_t at, const EsListOption& option)
	{
		const std::string common = commonValue(option);
		const std::string text = settingsRowText(es_list_option_default(at, Utils::RustText::view(common)));
		return option.common == EsCommonValue::Text ? Utils::String::toUpper(text) : text;
	}

	void addListOption(Window* window, GuiSettings* page, const std::string& system, size_t at, const EsListOption& option)
	{
		if (option.group.text.length != 0)
			page->addGroup(settingsRowText(option.group));

		const std::string label = settingsRowText(option.label);
		const std::string setting = system + "." + Utils::RustText::text(option.key);
		const std::string current = Settings::getInstance()->getString(setting);
		auto choices = std::make_shared<Choices>(window, label, false);
		es_list_option_choices(at, Utils::RustText::view(current), choices.get(), [](void* choices, const EsRowLabel* text, EsText value, bool isChosen)
		    { static_cast<Choices*>(choices)->add(settingsRowText(*text), Utils::RustText::text(value), isChosen); });
		page->addWithDescription(label, _("DEFAULT VALUE") + " : " + defaultText(at, option), choices);
		page->addSaveFunc([page, choices, setting, reloadsGames = option.reloadsGames, resetsNames = option.resetsNames]
		    {
			if (!choices->changed() || !Settings::getInstance()->setString(setting, choices->getSelected()))
				return;
			page->setVariable("reloadAll", true);
			if (reloadsGames)
				page->setVariable("forceReloadGames", true);
			if (resetsNames)
			{
				SystemData::resetSettings();
				FileData::resetSettings();
			} });
	}

	void addFileExtensions(Window* window, GuiSettings* page, SystemData* system)
	{
		const std::string setting = system->getName() + ".HiddenExt";
		const std::string hiddenSetting = Settings::getInstance()->getString(setting);
		auto shown = std::make_shared<Choices>(window, _("FILE EXTENSIONS"), true);
		std::vector<std::string> names;
		for (const auto& extension : system->getExtensions())
		{
			std::string name;
			es_extension_name(Utils::RustText::view(extension), &name, Utils::RustText::append);
			names.push_back(name);
			shown->add(extension, names.back(), !es_extension_hidden(Utils::RustText::view(hiddenSetting), Utils::RustText::view(names.back())));
		}

		page->addWithLabel(_("FILE EXTENSIONS"), shown);
		page->addSaveFunc([page, setting, names, shown]
		    {
			const auto kept = shown->getSelectedObjects();
			const auto all = Utils::RustText::views(names);
			const auto keptViews = Utils::RustText::views(kept);
			std::string left;
			es_choices_left_out({ all.data(), all.size() }, { keptViews.data(), keptViews.size() }, &left, Utils::RustText::append);
			if (!Settings::getInstance()->setString(setting, left))
				return;
			Settings::getInstance()->saveFile();
			page->setVariable("reloadAll", true);
			page->setVariable("forceReloadGames", true); });
	}
}   // namespace

void GuiMenuPages::addThemeGamelistSystemOptions(ThemeConfigurationContext& context)
{
	if (context.systemTheme.empty())
		return;

	es_list_options(&context, [](void* context, size_t at, const EsListOption* option)
	    {
		const auto& page = *static_cast<ThemeConfigurationContext*>(context);
		addListOption(page.window, page.gui, page.system->getName(), at, *option); });

	if (!context.system->isCollection() && context.system->isGameSystem())
		addFileExtensions(context.window, context.gui, context.system);
}
