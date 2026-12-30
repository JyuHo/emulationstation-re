#include "Paths.h"

#include "es_rust_paths.h"

// Reads emulationstation.ini for the paths that are already in Rust. The constructor of Paths makes
// the discovery and the overrides in Rust (es-utils/src/paths.rs); this keeps the old private entry
// point for a later reload, with the mirror of the members kept in step.
void Paths::loadCustomConfiguration(bool overridesOnly)
{
	syncState();
	es_paths_load_custom_configuration(rustState(), rustHost(), overridesOnly);
	refreshMirrors();
}
