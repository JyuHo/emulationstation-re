// The state setters of the save state host: the old backups and the new slot remembered during a
// game launch.
#include "SaveStateRustHost.h"

#include "SaveState.h"
#include "utils/RustText.h"

void SaveStateRustHost::setNewSlotFile(void*, void* state, EsText path)
{
	SaveState* found = static_cast<SaveState*>(state);
	if (found != nullptr)
		found->mNewSlotFile = Utils::RustText::text(path);
}

void SaveStateRustHost::setNewSlotChecksum(void*, void* state, EsText checksum)
{
	SaveState* found = static_cast<SaveState*>(state);
	if (found != nullptr)
		found->mNewSlotCheckSum = Utils::RustText::text(checksum);
}

void SaveStateRustHost::setAutoFileBackup(void*, void* state, EsText path)
{
	SaveState* found = static_cast<SaveState*>(state);
	if (found != nullptr)
		found->mAutoFileBackup = Utils::RustText::text(path);
}

void SaveStateRustHost::setAutoImageBackup(void*, void* state, EsText path)
{
	SaveState* found = static_cast<SaveState*>(state);
	if (found != nullptr)
		found->mAutoImageBackup = Utils::RustText::text(path);
}
