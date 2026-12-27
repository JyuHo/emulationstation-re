#pragma once
#ifndef ES_APP_EMULATOR_CHOICES_H
#define ES_APP_EMULATOR_CHOICES_H

#include "CustomFeatures.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <cstdint>
#include <vector>

// Shows the emulators of a system to Rust, that chooses among them: rust/es-utils/src/emulator_choice.rs.
// Only valid as long as the list of the system does not change.
class EmulatorChoices
{
  public:
	explicit EmulatorChoices(const std::vector<EmulatorData>& emulators)
	{
		using Utils::RustText::view;

		size_t count = 0;
		for (const auto& emulator : emulators)
			count += emulator.cores.size();

		// The emulators point to their cores, that must not move
		mCores.reserve(count);
		mEmulators.reserve(emulators.size());
		for (const auto& emulator : emulators)
		{
			const EsCoreChoice* cores = mCores.data() + mCores.size();
			for (const auto& core : emulator.cores)
				mCores.push_back({ view(core.name), view(core.customCommandLine), static_cast<uint32_t>(core.features), core.netplay, core.isDefault });
			mEmulators.push_back({ view(emulator.name), view(emulator.customCommandLine), static_cast<uint32_t>(emulator.features), { cores, emulator.cores.size() } });
		}
	}

	EmulatorChoices(const EmulatorChoices&) = delete;
	EmulatorChoices& operator=(const EmulatorChoices&) = delete;

	EsEmulatorChoices get() const
	{
		return { mEmulators.data(), mEmulators.size() };
	}

  private:
	std::vector<EsCoreChoice> mCores;
	std::vector<EsEmulatorChoice> mEmulators;
};

#endif   // ES_APP_EMULATOR_CHOICES_H
