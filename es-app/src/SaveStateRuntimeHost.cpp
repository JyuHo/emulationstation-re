// The repository and settings callbacks of the save state host: the incremental support, the next
// free slot, the player choices and the renumbering at the end of a game.
#include "SaveStateRustHost.h"

#include "FileData.h"
#include "SaveState.h"
#include "SaveStateRepository.h"
#include "SystemConf.h"
#include "SystemData.h"

bool SaveStateRustHost::repositorySupportsIncremental(void*, void* game)
{
	FileData* data = static_cast<FileData*>(game);
	if (data == nullptr)
		return false;
	FileData* source = data->getSourceFileData();
	SystemData* system = source != nullptr ? source->getSystem() : nullptr;
	SaveStateRepository* repository = system != nullptr ? system->getSaveStateRepository() : nullptr;
	return repository != nullptr && repository->supportsIncrementalSaveStates();
}

int32_t SaveStateRustHost::nextFreeSlot(void*, void* state, void* game)
{
	FileData* data = static_cast<FileData*>(game);
	if (data == nullptr)
		return -99;
	SaveState* found = static_cast<SaveState*>(state);
	return SaveStateRepository::getNextFreeSlot(data, found != nullptr ? found->config : nullptr);
}

bool SaveStateRustHost::increments(void*)
{
	return SystemConf::getIncrementalSaveStates();
}

bool SaveStateRustHost::usesCurrentSlot(void*)
{
	return SystemConf::getIncrementalSaveStatesUseCurrentSlot();
}

void SaveStateRustHost::renumberSlots(void*, void* game, void* state)
{
	SaveState* found = static_cast<SaveState*>(state);
	FileData* data = static_cast<FileData*>(game);
	if (found != nullptr && found->config != nullptr && data != nullptr)
		SaveStateRepository::renumberSlots(data, found->config);
}
