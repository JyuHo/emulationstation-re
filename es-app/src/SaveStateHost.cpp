// The assembly of the host that gives SaveState, the repository and the files to the save state
// rules of Rust. The callbacks live in separate files.
#include "SaveStateRustHost.h"

#include "es_rust_save_state.h"

const EsSaveStateHost& SaveStateRustHost::host()
{
	static const EsSaveStateHost host = {
		nullptr,
		SaveStateRustHost::hasConfig,
		SaveStateRustHost::configIncremental,
		SaveStateRustHost::configIsActive,
		SaveStateRustHost::configEmulator,
		SaveStateRustHost::configCore,
		SaveStateRustHost::slot,
		SaveStateRustHost::raCommands,
		SaveStateRustHost::fileName,
		SaveStateRustHost::screenshot,
		SaveStateRustHost::newSlotFile,
		SaveStateRustHost::newSlotChecksum,
		SaveStateRustHost::autoFileBackup,
		SaveStateRustHost::autoImageBackup,
		SaveStateRustHost::setNewSlotFile,
		SaveStateRustHost::setNewSlotChecksum,
		SaveStateRustHost::setAutoFileBackup,
		SaveStateRustHost::setAutoImageBackup,
		SaveStateRustHost::repositorySupportsIncremental,
		SaveStateRustHost::nextFreeSlot,
		SaveStateRustHost::increments,
		SaveStateRustHost::usesCurrentSlot,
		SaveStateRustHost::renumberSlots,
		SaveStateRustHost::stateFilename,
		SaveStateRustHost::exists,
		SaveStateRustHost::removeFile,
		SaveStateRustHost::renameFile,
		SaveStateRustHost::copyFile,
		SaveStateRustHost::md5,
	};
	return host;
}
