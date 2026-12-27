// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

// Bezel lookup: the bezel setting names a decoration set, or AUTO walks the
// default sets in order. A set gives the game's overlay, then the system's,
// then its default.png (Batocera's layout), in The Bezel Project or Batocera
// folders. The result is a .png image or the .cfg of a shader overlay.

// The C++ code that es-utils/src/decorations.rs replaced.
#include "Decorations.h"
#include "DecorationFiles.h"
#include "util/Text.h"

#include <string>
#include <vector>

namespace es::launcher::reference::decorations
{
	namespace
	{
		namespace fs = std::filesystem;

		using files::childNoCase;
		using files::overlayIn;
		using Sets = std::vector<std::string>;

		// The copies of one set: it can exist both in the user and in the system folders
		std::vector<fs::path> setDirectories(const LaunchContext& ctx, const std::string& set)
		{
			std::vector<fs::path> setDirs;
			for (const fs::path& root : ctx.paths.decorations)
				if (auto setDir = childNoCase(root, set))
					setDirs.push_back(*setDir);
			return setDirs;
		}

		// The Bezel Project names Mega Drive folders after the Genesis
		std::vector<std::string> systemNames(const LaunchContext& ctx)
		{
			if (ctx.game.system == "megadrive")
				return { ctx.game.system, "genesis" };
			return { ctx.game.system };
		}

		// The game: in a folder of its system, or directly in games/ as Batocera also reads it
		std::optional<fs::path> gameOverlay(const LaunchContext& ctx, const fs::path& setDir, Kind kind)
		{
			const std::string game = ctx.game.rom.stem().string();
			for (const std::string& system : systemNames(ctx))
			{
				for (const fs::path& parent : { setDir, setDir / "games", setDir / "GameBezels" })
					if (auto systemDir = childNoCase(parent, system))
						if (auto overlay = overlayIn(*systemDir, game, kind))
							return overlay;
			}
			return overlayIn(setDir / "games", game, kind);
		}

		std::optional<fs::path> systemOverlay(const LaunchContext& ctx, const fs::path& setDir, Kind kind)
		{
			for (const std::string& system : systemNames(ctx))
			{
				for (const fs::path& parent : { setDir, setDir / "systems" })
					if (auto overlay = overlayIn(parent, system, kind))
						return overlay;
			}
			return std::nullopt;
		}

		// The game's overlay in every copy of the set, then the system's
		std::optional<fs::path> specificOverlay(const LaunchContext& ctx, const std::string& set, Kind kind)
		{
			const std::vector<fs::path> setDirs = setDirectories(ctx, set);
			for (const fs::path& setDir : setDirs)
				if (auto overlay = gameOverlay(ctx, setDir, kind))
					return overlay;

			for (const fs::path& setDir : setDirs)
				if (auto overlay = systemOverlay(ctx, setDir, kind))
					return overlay;
			return std::nullopt;
		}

		std::optional<fs::path> defaultOverlay(const LaunchContext& ctx, const std::string& set, Kind kind)
		{
			for (const fs::path& setDir : setDirectories(ctx, set))
				if (auto overlay = overlayIn(setDir, "default", kind))
					return overlay;
			return std::nullopt;
		}

		// Every set's game and system overlays before any set's default.png, so a generic
		// default never hides a real bezel of a later set
		std::optional<fs::path> firstOverlay(const LaunchContext& ctx, const Sets& sets, Kind kind)
		{
			for (const std::string& set : sets)
				if (auto overlay = specificOverlay(ctx, set, kind))
					return overlay;

			for (const std::string& set : sets)
				if (auto overlay = defaultOverlay(ctx, set, kind))
					return overlay;
			return std::nullopt;
		}
	}   // namespace

	std::optional<fs::path> find(const LaunchContext& ctx, Kind kind, Scope scope)
	{
		const std::string value = ctx.settings.getString("bezel");
		const std::string set = util::lower(value);
		const bool standalone = scope == Scope::Standalone;

		if (set == "none")
			return std::nullopt;

		// AUTO: the player's default sets first, then The Bezel Project as installed from the
		// content menu. A set without a matching overlay is skipped.
		if (set.empty() || set == "auto")
		{
			if (standalone)
				return firstOverlay(ctx, { "default_standalone", "thebezelproject", "default", "default_unglazed" }, kind);
			return firstOverlay(ctx, { "default", "default_unglazed", "thebezelproject" }, kind);
		}

		// The chosen set, with its own default.png: the player picked it for every system
		if (auto overlay = firstOverlay(ctx, { value }, kind))
			return overlay;

		// A set may not cover every system: The Bezel Project ships GameCube but no Wii
		// assets. Fall back to the bundled standalone set so the system still gets a bezel.
		if (standalone)
			return firstOverlay(ctx, { "default_standalone", "default", "default_unglazed", "thebezelproject" }, kind);
		return std::nullopt;
	}
}   // namespace es::launcher::reference::decorations
