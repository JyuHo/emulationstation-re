#include "SystemData.h"

#include "es_rust_system_selection.h"
#include "utils/RustText.h"

const EsSystemSelectionHost& systemSelectionHost();

SystemData* SystemData::getSystem(const std::string& name)
{
	return static_cast<SystemData*>(es_system_by_name(&systemSelectionHost(), Utils::RustText::view(name)));
}

SystemData* SystemData::getFirstVisibleSystem()
{
	return static_cast<SystemData*>(es_system_first_visible(&systemSelectionHost()));
}
