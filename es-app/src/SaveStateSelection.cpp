#include "SaveStateSelection.h"

#include "SaveStateConfigFile.h"

#include "es_rust.h"
#include "utils/RustText.h"

using namespace Utils::RustText;

static EsStateConfigRef refOf(const SaveStateConfig* config)
{
	return config == nullptr ? EsStateConfigRef{} : EsStateConfigRef{ view(config->emulator), view(config->core) };
}

bool SaveStateSelection::hasExplicitEmulator(const SaveStateConfig* config)
{
	return es_state_selection_has_explicit(refOf(config).emulator);
}

std::string SaveStateSelection::emulatorFor(const std::string& currentEmulator, const SaveStateConfig* config)
{
	return text(es_state_selection_emulator(view(currentEmulator), refOf(config)));
}

std::string SaveStateSelection::coreFor(const std::string& currentCore, const SaveStateConfig* config)
{
	return text(es_state_selection_core(view(currentCore), refOf(config)));
}
