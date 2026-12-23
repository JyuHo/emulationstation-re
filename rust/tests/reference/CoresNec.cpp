// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/cores/arcade.rs replaced.
#include "reference/CoreBase.h"
#include "reference/CoreHelpers.h"
#include "reference/CoreRegistry.h"
#include "reference/Cores.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace es::launcher::reference::retroarch
{
	using detail::nesOverscan;
	using detail::noBezel;
	using detail::option;

	namespace
	{
		class Pce : public Core
		{
		  public:
			explicit Pce(bool fast)
			    : m_fast(fast) {}

			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				// no 16 sprites per line limit
				o.set(m_fast ? "pce_fast_nospritelimit" : "pce_nospritelimit", settingOr(ctx, "pce_nospritelimit", "enabled"));
			}

			std::optional<std::string> deviceType(const LaunchContext& ctx, int player) const override
			{
				if (player != 1)
					return std::nullopt;
				return settingOr(ctx, "controller1_pce", "1");
			}

		  private:
			bool m_fast;
		};

		class MednafenSupergrafx : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				// no 16 sprites per line limit
				option(ctx, o, "sgx_nospritelimit", "enabled");
			}
		};

		class MednafenWswan : public Core
		{
		  public:
			// the player's choice, else manual (Batocera picks portrait for the games it decorates at 90°)
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "wswan_rotate_display", "manual");
			}

			void setConfig(const LaunchContext& ctx, ConfigFile& config) const override
			{
				option(ctx, config, "wswan_rotate_display", "manual");
			}
		};
	}   // namespace

	void addNecCores(CoreMap& cores)
	{
		// Batocera calls Beetle PCE "pce" and "pce_fast", the libraries are mednafen_pce(_fast)
		cores.emplace("pce", std::make_unique<Pce>(false));
		cores.emplace("mednafen_pce", std::make_unique<Pce>(false));
		cores.emplace("pce_fast", std::make_unique<Pce>(true));
		cores.emplace("mednafen_pce_fast", std::make_unique<Pce>(true));
		cores.emplace("mednafen_supergrafx", std::make_unique<MednafenSupergrafx>());
		cores.emplace("mednafen_wswan", std::make_unique<MednafenWswan>());
	}

}   // namespace es::launcher::reference::retroarch
