// The backup getters of the save state host: the new slot, its checksum and the automatic backups
// remembered by a SaveState during a launch.
#include "SaveStateRustHost.h"

#include "SaveState.h"

#include <string>

namespace
{
	SaveState* asState(void* state)
	{
		return static_cast<SaveState*>(state);
	}

	void appendText(const std::string& text, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}
}   // namespace

void SaveStateRustHost::newSlotFile(void*, void* state, void* out, EsAppend append)
{
	SaveState* found = asState(state);
	if (found != nullptr)
		appendText(found->mNewSlotFile, out, append);
}

void SaveStateRustHost::newSlotChecksum(void*, void* state, void* out, EsAppend append)
{
	SaveState* found = asState(state);
	if (found != nullptr)
		appendText(found->mNewSlotCheckSum, out, append);
}

void SaveStateRustHost::autoFileBackup(void*, void* state, void* out, EsAppend append)
{
	SaveState* found = asState(state);
	if (found != nullptr)
		appendText(found->mAutoFileBackup, out, append);
}

void SaveStateRustHost::autoImageBackup(void*, void* state, void* out, EsAppend append)
{
	SaveState* found = asState(state);
	if (found != nullptr)
		appendText(found->mAutoImageBackup, out, append);
}
