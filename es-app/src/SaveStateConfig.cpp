#include "SaveStateConfigFile.h"

#include "es_rust.h"
#include "utils/RustText.h"

SaveStateConfig::SaveStateConfig()
{
	nofileextension = true;
	gameKey = "rom";
	firstslot = 0;
	romGroup = 1;    // should be computed (but always 1)
	slotGroup = 2;   // should be computed (but always 2)
	extraGroup = 0;
	incremental = false;
	autosave = false;
	racommands = false;
}

bool SaveStateConfig::equals(const std::shared_ptr<SaveStateConfig>& other)
{
	using Utils::RustText::view;

	const EsStateConfigKey own = { view(directory), view(emulator), view(core), view(file) };
	const EsStateConfigKey theirs = { view(other->directory), view(other->emulator), view(other->core), view(other->file) };
	return es_state_same(&own, &theirs);
}
