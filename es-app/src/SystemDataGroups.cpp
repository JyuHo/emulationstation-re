// System groups.
//
// Groups are virtual systems made of child systems; these helpers resolve the
// group name, its children and the parent group of a child.
#include "SystemDataGroups.h"

#include "es_rust_system_selection.h"
#include "utils/RustText.h"

using Utils::RustText::view;

const EsSystemSelectionHost& systemSelectionHost();

const std::string& SystemGroups::groupOf(const SystemData* system)
{
	// a system without an environment is in no group
	static const std::string none;
	const SystemEnvironmentData* environment = system != nullptr ? system->getSystemEnvData() : nullptr;
	return environment != nullptr ? environment->mGroup : none;
}

bool SystemGroups::isUngrouped(const SystemData* system)
{
	if (system == nullptr)
		return false;

	return es_system_is_ungrouped(&systemSelectionHost(), const_cast<SystemData*>(system));
}

bool SystemData::isGroupChildSystem()
{
	return es_system_is_group_child(&systemSelectionHost(), this);
}

std::unordered_set<std::string> SystemData::getGroupChildSystemNames(const std::string& groupName)
{
	std::unordered_set<std::string> names;
	const auto add = [](void* out, EsText name) noexcept
	{ static_cast<std::unordered_set<std::string>*>(out)->insert(Utils::RustText::text(name)); };
	es_system_group_child_names(&systemSelectionHost(), view(groupName), &names, add);
	return names;
}

SystemData* SystemData::getParentGroupSystem()
{
	return static_cast<SystemData*>(es_system_parent_group(&systemSelectionHost(), this));
}
