// The host that gives the incompatible extensions of the emulators to the rules of Rust.
#include "FileDataEmulatorHost.h"

#include "FileDataEmulatorViews.h"
#include "es_rust_app_custom_filters.h"
#include "utils/RustText.h"

bool fileExtensionCompatible(const std::string& path, const std::string& emulator, const std::string& core,
    const std::vector<EmulatorData>& emulators)
{
	const std::vector<EmulatorExtensionViews> states = readEmulatorExtensionViews(emulators);
	std::vector<EsAppEmulatorExtensions> views;
	views.reserve(states.size());
	for (const EmulatorExtensionViews& state : states)
		views.push_back({ state.name, { state.incompatible.data(), state.incompatible.size() }, state.cores.data(), state.cores.size() });
	return es_game_extension_compatible(Utils::RustText::view(path), Utils::RustText::view(emulator), Utils::RustText::view(core), views.data(), views.size());
}
