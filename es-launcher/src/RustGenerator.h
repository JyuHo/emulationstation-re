// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#pragma once

#include "es-launcher/Generator.h"

namespace es::launcher
{
	// Starts the emulators whose generator is in Rust (rust/es-launch): gives it the launch, and
	// makes a Command of its answer. It registers itself under the name of each of them.
	class RustGenerator : public Generator
	{
	  public:
		Command configure(const LaunchContext& ctx) override;
		void cleanup(const LaunchContext& ctx) override;
	};
}   // namespace es::launcher
