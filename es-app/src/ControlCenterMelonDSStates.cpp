// melonDS save states of the control center. melonDS has no command line option for a state
// file: it keeps slot N of a game next to its saves, as <saves>/<system>/<rom stem>.mlN, and
// loads it with F1 ... F8 while the game runs. The panel lists these files itself, with the
// thumbnail it captured next to the slot when the state was saved.
#include "ControlCenter.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Paths.h"
#include "utils/FileSystemUtil.h"

#include <string>

// The file of slot 1 to 8 for the running game, or "" without a game or a system
std::string ControlCenter::melonDSStatePath(int slot) const
{
	if (mGame == nullptr || slot < 1 || slot > 8)
		return "";

	FileData* source = mGame->getSourceFileData();
	if (source == nullptr || source->getSystem() == nullptr)
		return "";

	const std::string directory = Utils::FileSystem::combine(Paths::getSavesPath(), source->getSystem()->getName());
	const std::string stem = Utils::FileSystem::getStem(source->getPath());
	return Utils::FileSystem::combine(directory, stem + ".ml" + std::to_string(slot));
}

// One panel row per slot file that exists, in slot order
void ControlCenter::addMelonDSStates()
{
	for (int slot = 1; slot <= 8; ++slot)
	{
		const std::string path = melonDSStatePath(slot);
		if (!Utils::FileSystem::exists(path))
			continue;

		SaveEntry entry;
		entry.display.slot = slot;
		entry.display.label = _("SLOT") + " " + std::to_string(slot);
		entry.display.date = Utils::FileSystem::getFileModificationDate(path).toLocalTimeString();
		// the thumbnail sendMelonDSSave() captured before the state was written
		if (Utils::FileSystem::exists(path + ".png"))
			entry.display.thumbnail = path + ".png";
		entry.fileName = path;
		entry.melonDS = true;
		mSaveEntries.push_back(entry);
	}
}
