#include "SaveStateSelection.h"

#include "SaveStateConfigFile.h"

#include "es_rust.h"
#include "utils/RustText.h"

namespace SaveStateSelection
{
	namespace
	{
		const EsStateConfigRef* refOf(const SaveStateConfig* config)
		{
			if (config == nullptr)
				return nullptr;

			static thread_local EsStateConfigRef ref;
			ref = { Utils::RustText::view(config->emulator), Utils::RustText::view(config->core) };
			return &ref;
		}
	}   // namespace

	bool hasExplicitEmulator(const SaveStateConfig* config)
	{
		return es_state_selection_has_explicit(refOf(config));
	}

	std::string emulatorFor(const std::string& currentEmulator, const SaveStateConfig* config)
	{
		return Utils::RustText::text(es_state_selection_emulator(Utils::RustText::view(currentEmulator), refOf(config)));
	}

	std::string coreFor(const std::string& currentCore, const SaveStateConfig* config)
	{
		return Utils::RustText::text(es_state_selection_core(Utils::RustText::view(currentCore), refOf(config)));
	}
}   // namespace SaveStateSelection
