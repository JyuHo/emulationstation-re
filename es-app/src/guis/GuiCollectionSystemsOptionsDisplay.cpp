// The lists of systems in the page of the collections.
#include "guis/GuiCollectionSystemsOptions.h"

#include "LocaleES.h"
#include "es_rust_ui_finish.h"
#include "guis/CollectionsPageLists.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"

#include <algorithm>

void GuiCollectionSystemsOptions::addSystemsDisplayed()
{
	std::vector<SystemData*> systems;
	std::ranges::copy_if(SystemData::sSystemVector, std::back_inserter(systems), [](SystemData* system)
	    { return !system->isCollection(); });

	const auto hidden = Utils::String::split(Settings::getInstance()->getString("HiddenSystems"), ';');
	auto shown = std::make_shared<Names>(mWindow, _("SYSTEMS DISPLAYED"), true);
	CollectionsPage::addSystems(*shown, systems, [&](SystemData* system)
	    { shown->add(system->getFullName(), system->getName(), std::ranges::find(hidden, system->getName()) == hidden.cend(), false); });
	addWithLabel(_("SYSTEMS DISPLAYED"), shown);

	addSaveFunc([this, shown, systems]
	    {
		const auto chosen = shown->getSelectedObjects();
		std::vector<std::string> names, hiddenNames;
		for (SystemData* system : systems)
		{
			names.push_back(system->getName());
			if (std::ranges::find(chosen, system->getName()) == chosen.cend())
				hiddenNames.push_back(system->getName());
		}
		if (CollectionsPage::save("HiddenSystems", ';', names, hiddenNames))
			setVariable("reloadSystems", true); });
}

// The systems that are shown in another one, and that can leave it
void GuiCollectionSystemsOptions::addGroupedSystems()
{
	const auto isUngrouped = [](const std::string& system)
	{ return Settings::getInstance()->getBool(system + ".ungroup"); };

	const auto names = SystemData::getAllGroupNames();
	std::vector<std::string> groups(names.cbegin(), names.cend()), listed;
	std::ranges::sort(groups);

	auto grouped = std::make_shared<Names>(mWindow, _("GROUPED SYSTEMS"), true);
	for (const std::string& group : groups)
	{
		SystemData* parent = SystemData::getSystem(group);
		const auto children = SystemData::getGroupChildSystemNames(group);
		const auto texts = Utils::RustText::views(children);
		std::vector<std::string> systems;
		es_grouped_systems(Utils::RustText::view(group), parent != nullptr, { texts.data(), texts.size() }, Settings::HideUniqueGroups(), &systems, Utils::RustText::addItem);
		if (systems.empty())
			continue;

		grouped->addGroup(Utils::String::toUpper(parent != nullptr ? parent->getFullName() : group));
		const bool groupUngrouped = isUngrouped(group);
		for (const std::string& name : systems)
		{
			SystemData* system = SystemData::getSystem(name);
			grouped->add(system != nullptr ? system->getFullName() : name, name, es_grouped_system_checked(groupUngrouped, !groupUngrouped && isUngrouped(name)), false);
			listed.push_back(name);
		}
	}
	if (listed.empty())
		return;

	addWithLabel(_("GROUPED SYSTEMS"), grouped);
	addSaveFunc([this, grouped, groups, listed]
	    {
		// each system has its own setting
		const auto chosen = grouped->getSelectedObjects();
		const auto groupViews = Utils::RustText::views(groups);
		const auto listedViews = Utils::RustText::views(listed);
		const auto chosenViews = Utils::RustText::views(chosen);
		if (es_collection_grouped_saves({ groupViews.data(), groupViews.size() }, { listedViews.data(), listedViews.size() }, { chosenViews.data(), chosenViews.size() }, nullptr,
		        [](void*, EsText name)
		        { return Settings::getInstance()->getBool(Utils::RustText::text(name) + ".ungroup"); },
		        [](void*, EsText name, bool value)
		        { Settings::getInstance()->setBool(Utils::RustText::text(name) + ".ungroup", value); }))
			setVariable("reloadSystems", true); });
}

// It only affects the next start
void GuiCollectionSystemsOptions::addStartSystem()
{
	const std::string start = Settings::getInstance()->getString("StartupSystem");
	auto list = std::make_shared<Names>(mWindow, _("START ON SYSTEM"), false);
	list->add(_("NONE"), "", start.empty());
	list->add(_("RESTORE LAST SELECTED"), "lastsystem", start == "lastsystem");

	std::vector<SystemData*> systems;
	std::ranges::copy_if(SystemData::sSystemVector, std::back_inserter(systems), [](SystemData* system)
	    { return system->isVisible(); });
	CollectionsPage::addSystems(*list, systems, [&](SystemData* system)
	    { list->add(system->getName(), system->getName(), start == system->getName()); });

	if (!list->hasSelection())
		list->selectFirstItem();

	addWithLabel(_("START ON SYSTEM"), list);
	addSaveFunc([list]
	    {
		Settings::getInstance()->setString("StartupSystem", list->getSelected());
		Settings::getInstance()->setString("LastSystem", ""); });
}
