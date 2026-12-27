// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

// Bezel lookup: the bezel setting names a decoration set, or AUTO walks the
// default sets in order. A set gives the game's overlay, then the system's,
// then its default.png (Batocera's layout), in The Bezel Project or Batocera
// folders. The result is a .png image or the .cfg of a shader overlay. The
// search is in Rust: rust/es-utils/src/decorations.rs.

#include "util/Decorations.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

namespace es::launcher::decorations
{
	std::optional<std::filesystem::path> find(const LaunchContext& ctx, Kind kind, Scope scope)
	{
		using Utils::RustText::view;

		std::vector<EsText> roots;
		for (const std::filesystem::path& root : ctx.paths.decorations)
			roots.push_back(view(root.native()));
		const std::string game = ctx.game.rom.stem().string();
		const std::string choice = ctx.settings.getString("bezel");

		const EsDecorationSearch search{ { roots.data(), roots.size() }, view(ctx.game.system), view(game), view(choice),
			kind == Kind::Image, scope == Scope::Standalone };
		std::string path;
		if (!es_decoration_find(&search, &path, Utils::RustText::append))
			return std::nullopt;
		return path;
	}
}   // namespace es::launcher::decorations
