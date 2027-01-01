// Builds the views of the incompatible extensions of the emulators for Rust.
#include "FileDataEmulatorViews.h"

#include "CustomFeatures.h"
#include "utils/RustText.h"

namespace
{
	std::vector<EsText> textViews(const std::vector<std::string>& values)
	{
		std::vector<EsText> views;
		views.reserve(values.size());
		for (const std::string& value : values)
			views.push_back(Utils::RustText::view(value));
		return views;
	}
}   // namespace

std::vector<EmulatorExtensionViews> readEmulatorExtensionViews(const std::vector<EmulatorData>& emulators)
{
	std::vector<EmulatorExtensionViews> states;
	states.reserve(emulators.size());
	for (const EmulatorData& emulator : emulators)
	{
		EmulatorExtensionViews state;
		state.name = Utils::RustText::view(emulator.name);
		state.incompatible = textViews(emulator.incompatibleExtensions);
		state.cores.reserve(emulator.cores.size());
		state.coreIncompatible.reserve(emulator.cores.size());
		for (const CoreData& core : emulator.cores)
		{
			state.coreIncompatible.emplace_back();
			std::vector<EsText>& incompatible = state.coreIncompatible.back();
			incompatible.reserve(core.incompatibleExtensions.size());
			for (const std::string& extension : core.incompatibleExtensions)
				incompatible.push_back(Utils::RustText::view(extension));
			state.cores.push_back({ Utils::RustText::view(core.name), { incompatible.data(), incompatible.size() } });
		}
		states.push_back(std::move(state));
	}
	return states;
}
