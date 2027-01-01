// The configuration getters of the save state host: the layout, the slot, the RetroArch flag and
// the main file of a SaveState.
#include "SaveStateRustHost.h"

#include "FileData.h"
#include "SaveState.h"
#include "SaveStateConfig.h"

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

bool SaveStateRustHost::hasConfig(void*, void* state)
{
	return asState(state) != nullptr && asState(state)->config != nullptr;
}

bool SaveStateRustHost::configIncremental(void*, void* state)
{
	SaveState* found = asState(state);
	return found != nullptr && found->config != nullptr && found->config->incremental;
}

bool SaveStateRustHost::configIsActive(void*, void* state, void* game)
{
	SaveState* found = asState(state);
	FileData* data = static_cast<FileData*>(game);
	return found != nullptr && found->config != nullptr && data != nullptr && found->config->isActiveConfig(data);
}

void SaveStateRustHost::configEmulator(void*, void* state, void* out, EsAppend append)
{
	SaveState* found = asState(state);
	if (found != nullptr && found->config != nullptr)
		appendText(found->config->emulator, out, append);
}

void SaveStateRustHost::configCore(void*, void* state, void* out, EsAppend append)
{
	SaveState* found = asState(state);
	if (found != nullptr && found->config != nullptr)
		appendText(found->config->core, out, append);
}

int32_t SaveStateRustHost::slot(void*, void* state)
{
	return asState(state) != nullptr ? asState(state)->slot : -99;
}

bool SaveStateRustHost::raCommands(void*, void* state)
{
	return asState(state) != nullptr && asState(state)->racommands;
}

void SaveStateRustHost::fileName(void*, void* state, void* out, EsAppend append)
{
	SaveState* found = asState(state);
	if (found != nullptr)
		appendText(found->fileName, out, append);
}

void SaveStateRustHost::screenshot(void*, void* state, void* out, EsAppend append)
{
	SaveState* found = asState(state);
	if (found != nullptr)
		appendText(found->getScreenShot(), out, append);
}
