#include "SaveStateConfigFile.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <string>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	struct Name
	{
		std::string rom;
		std::string extra;
		int slot = 0;
	};

	void keepName(void* out, const EsState* state)
	{
		*static_cast<Name*>(out) = { text(state->game), text(state->extra), state->slot };
	}
}   // namespace

bool SaveStateConfig::readFile(const std::string& filename, void* out, void (*set)(void* out, const EsState* state)) const
{
	const std::string none;
	const EsStatePatterns patterns = { view(file), view(image), view(autosave ? autosave_file : none), view(autosave ? autosave_image : none), romGroup, slotGroup, extraGroup };
	return es_state_read(&patterns, view(filename), out, set);
}

bool SaveStateConfig::matchSlotFile(const std::string& filename, std::string& romName, int& slot, std::string* extra) const
{
	Name name;
	if (!readFile(filename, &name, keepName) || name.slot < 0)
		return false;

	romName = name.rom;
	slot = name.slot;
	if (extra != nullptr)
		*extra = name.extra;
	return true;
}

bool SaveStateConfig::matchAutoFile(const std::string& filename, std::string& romName) const
{
	Name name;
	if (!readFile(filename, &name, keepName) || name.slot >= 0)
		return false;

	romName = name.rom;
	return true;
}
