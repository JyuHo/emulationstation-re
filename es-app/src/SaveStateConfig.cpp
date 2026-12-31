#include "SaveStateConfigFile.h"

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
