#include "Paths.h"

#include "es_rust_paths.h"
#include "utils/RustText.h"

// File lookups used by version/about metadata and by themes: system files are searched in the
// executable data dirs before the config dir, while an EmulationStation file also checks the resource
// bundle. The order of the folders is in es-utils/src/paths.rs.
std::string Paths::findSystemFile(const std::string& fileName)
{
	Paths* instance = getInstance();
	instance->syncState();

	std::string result;
	es_paths_find_system_file(rustState(), rustHost(), Utils::RustText::view(fileName), &result, Utils::RustText::append);
	return result;
}

std::string Paths::findEmulationStationFile(const std::string& fileName)
{
	Paths* instance = getInstance();
	instance->syncState();

	std::string result;
	es_paths_find_emulationstation_file(rustState(), rustHost(), Utils::RustText::view(fileName), &result, Utils::RustText::append);
	return result;
}
