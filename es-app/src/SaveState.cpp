#include "SaveState.h"
#include "SaveStateRustHost.h"
#include "SystemData.h"
#include "FileData.h"
#include "es_rust.h"
#include "es_rust_save_state.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "ApiSystem.h"
#include "FileData.h"
#include "SaveStateRepository.h"
#include "SystemConf.h"

using Utils::RustText::view;

std::string SaveState::makeStateFilename(int slot, bool fullPath, bool useImageGenerator) const
{
	const std::string& generator = useImageGenerator ? imageGenerator : fileGenerator;
	std::string ret;
	es_state_name_slot(view(generator), slot, &ret, Utils::RustText::append);

	if (fullPath)
		return Utils::FileSystem::combine(Utils::FileSystem::getParent(fileName), ret);

	return ret;
}

std::string SaveState::getScreenShot() const
{
  return screenshot;
}

std::string SaveState::setupSaveState(FileData* game, const std::string& command)
{
	std::string result;
	es_save_state_setup(&SaveStateRustHost::host(), this, game, view(command), &result, Utils::RustText::append);
	return result;
}

void SaveState::onGameEnded(FileData* game)
{
	es_save_state_ended(&SaveStateRustHost::host(), this, game);
}

void SaveState::remove() const
{
	if (!isSlotValid())
		return;

	if (!fileName.empty())
		Utils::FileSystem::removeFile(fileName);

	if (!getScreenShot().empty())
		Utils::FileSystem::removeFile(getScreenShot());
}

bool SaveState::copyToSlot(int slot, bool move) const
{
	return es_save_state_copy_to_slot(&SaveStateRustHost::host(), const_cast<SaveState*>(this), slot, move);
}
