// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

// The C++ code that es-launch/src/retroarch_challenge.rs replaced.
#include "reference/RetroArchMatch.h"

#include <algorithm>

namespace es::launcher::reference::retroarch
{
	void setMatch(const Netplay& netplay, ConfigFile& config)
	{
		config.set("netplay_password", netplay.password);
		config.set("netplay_spectate_password", netplay.password);
		config.set("netplay_public_announce", netplay.announce);
		// with a relay, nobody has to reach this computer
		config.set("netplay_nat_traversal", netplay.announce && netplay.relay.empty());
		config.set("netplay_use_mitm_server", !netplay.relay.empty());
		if (!netplay.relay.empty())
		{
			config.set("netplay_mitm_server", "custom");
			config.set("netplay_custom_mitm_server", netplay.relay);
		}
		if (netplay.ping > 0)
		{
			config.set("netplay_input_latency_frames_min", std::min((netplay.ping + 16) / 33, 4));
			config.set("netplay_input_latency_frames_range", 0);
		}
		config.set("netplay_start_as_spectator", false);
		config.set("netplay_max_connections", 1);
		for (const char* key : { "netplay_allow_pausing", "netplay_allow_slaves", "netplay_require_slaves" })
			config.set(key, false);
	}
}   // namespace es::launcher::reference::retroarch
