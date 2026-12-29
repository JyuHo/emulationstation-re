// Which systems go in which group, that Rust says.
//
// The folders of the groups are then made in SystemDataGroupFolders.cpp.
#include "SystemDataGroups.h"

#include "es_rust_system_groups.h"
#include "Settings.h"
#include "utils/RustText.h"

using namespace Utils;

namespace
{
	// The systems and the names of the hidden ones, as Rust wants them. They are only valid until one of them changes
	struct Members
	{
		std::vector<EsGroupMember> systems;
		std::vector<EsText> hidden;

		Members()
		{
			for (SystemData* system : SystemData::sSystemVector)
				systems.push_back({ RustText::view(system->getName()), RustText::view(SystemGroups::groupOf(system)), system->isCollection(), system->isGroupSystem(), SystemGroups::isUngrouped(system) });
			for (const auto& name : Settings::getInstance()->getHiddenSystems())
				hidden.push_back(RustText::view(name));
		}

		EsGroupMembers list() const
		{
			return { systems.data(), systems.size() };
		}
		EsTexts hiddenNames() const
		{
			return { hidden.data(), hidden.size() };
		}
	};

}   // namespace

SystemGroups SystemGroups::find()
{
	SystemGroups found;
	const auto leave = [](void* context, size_t place) noexcept
	{
		auto& [systems, parents, alone, groups] = *static_cast<SystemGroups*>(context);
		parents.push_back(systems[place]);
	};
	const auto leaveAlone = [](void* context, size_t place) noexcept
	{
		auto& [systems, parents, alone, groups] = *static_cast<SystemGroups*>(context);
		alone.push_back(systems[place]);
	};
	const auto make = [](void* context, const EsSystemGroup* group) noexcept
	{
		auto& [systems, parents, alone, groups] = *static_cast<SystemGroups*>(context);
		SystemGroup& made = groups.emplace_back(SystemGroup{ RustText::text(group->name), group->place < 0 ? nullptr : systems[group->place], group->isHidden, {} });
		for (size_t i = 0; i < group->systems.count; i++)
			made.children.push_back(systems[group->systems.items[i]]);
	};
	const Members members;
	const EsGroupsHost host{ &found, leave, leaveAlone, make };
	es_system_groups(members.list(), members.hiddenNames(), Settings::HideUniqueGroups(), &host);
	return found;
}

std::unordered_set<std::string> SystemData::getAllGroupNames()
{
	std::vector<std::string> names;
	const Members members;
	es_system_group_names(members.list(), members.hiddenNames(), &names, RustText::addItem);
	return { names.cbegin(), names.cend() };
}
