// The order of the systems in the menu is found in Rust: rust/es-utils/src/systems.rs
#include "CollectionSystemInternal.h"

#include "Settings.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::view;

void sortSystems(bool hasAllSystems)
{
	const std::vector<SystemData*> systems = SystemData::sSystemVector;

	std::vector<SystemMetadata> texts;   // until they are sorted
	texts.reserve(systems.size());
	std::vector<EsSortedSystem> sorted;
	for (SystemData* system : systems)
	{
		const SystemMetadata& data = texts.emplace_back(system->getSystemMetadata());
		sorted.push_back({ view(data.name), view(data.fullName), view(data.manufacturer), view(data.hardwareType), data.releaseYear, system->isCollection() });
	}

	const std::string sort = Settings::getInstance()->getString("SortSystems");
	std::vector<uint32_t> places(systems.size());
	es_system_order({ sorted.data(), sorted.size() }, view(sort), SystemData::IsManufacturerSupported, hasAllSystems, places.data());

	for (size_t i = 0; i < places.size(); i++)
		SystemData::sSystemVector[i] = systems[places[i]];
}
