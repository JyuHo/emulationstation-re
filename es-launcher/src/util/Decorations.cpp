// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

// Bezel and decoration lookup for the standalone launchers. A decoration set is
// a directory of overlays for the games of a system; the bezel setting chooses
// one set by name or leaves it on auto, which walks the default sets in order.
// The lookup checks the game overlay first, then the system one, then the
// set's own default.png, which Batocera sets use for every system they do not
// draw separately. It understands the flat The Bezel Project tree, its
// GameBezels variant and Batocera's games/ and systems/ folders. Folder and file names are matched without case so a theme installed
// with different capitalisation still works; the Mega Drive folders are also
// looked up under their Genesis name. The result is either a .png for an image
// overlay or the .cfg of a shader overlay, which the caller forwards to the
// window that draws the bezel.

#include "util/Decorations.h"
#include "util/Text.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

namespace es::launcher::decorations
{
	namespace
	{
		namespace fs = std::filesystem;

		using util::lower;
		using util::trim;

		std::optional<fs::path> childNoCase(const fs::path& dir, const std::string& name)
		{
			std::error_code ec;
			if (fs::exists(dir / name, ec))
				return dir / name;

			std::string wanted = lower(name);
			for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
			{
				if (lower(it->path().filename().string()) == wanted)
					return it->path();
			}
			return std::nullopt;
		}

		// A The Bezel Project .cfg is an input overlay of one full-screen image. Its PNG is the
		// actual bezel an external window can draw.
		std::optional<fs::path> imageFromConfig(const fs::path& config)
		{
			std::ifstream file(config);
			std::string line;
			while (std::getline(file, line))
			{
				const size_t equals = line.find('=');
				if (equals == std::string::npos)
					continue;

				if (trim(line.substr(0, equals)) != "overlay0_overlay")
					continue;

				std::string value = trim(line.substr(equals + 1));
				if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
					value = value.substr(1, value.size() - 2);

				std::error_code ec;
				fs::path image = config.parent_path() / value;
				if (!value.empty() && fs::exists(image, ec))
					return image;
			}

			return std::nullopt;
		}

		std::optional<fs::path> overlayIn(const fs::path& dir, const std::string& name, Kind kind)
		{
			if (kind == Kind::Image)
			{
				if (auto png = childNoCase(dir, name + ".png"))
					return png;

				if (auto config = childNoCase(dir, name + ".cfg"))
					return imageFromConfig(*config);

				return std::nullopt;
			}

			for (const char* extension : { ".cfg", ".png" })
			{
				if (auto file = childNoCase(dir, name + extension))
					return file;
			}
			return std::nullopt;
		}

		// The folders of one decoration set. A set can exist both in the user and in the system
		// decorations folder: each level is looked up in every copy before the next one.
		std::vector<fs::path> setDirectories(const LaunchContext& ctx, const std::string& set)
		{
			std::vector<fs::path> setDirs;
			for (const fs::path& root : ctx.paths.decorations)
				if (auto setDir = childNoCase(root, set))
					setDirs.push_back(*setDir);
			return setDirs;
		}

		// The overlay one decoration set draws for this game, then for its system.
		std::optional<fs::path> specificOverlay(const LaunchContext& ctx, const std::string& set, Kind kind)
		{
			// The Bezel Project names Mega Drive folders after the Genesis
			std::vector<std::string> systems = { ctx.game.system };
			if (ctx.game.system == "megadrive")
				systems.push_back("genesis");

			const std::string game = ctx.game.rom.stem().string();
			const std::vector<fs::path> setDirs = setDirectories(ctx, set);

			// The game: in a folder of its system, or directly in games/ as Batocera also reads it
			for (const fs::path& setDir : setDirs)
			{
				for (const std::string& system : systems)
				{
					for (const fs::path& parent : { setDir, setDir / "games", setDir / "GameBezels" })
					{
						if (auto systemDir = childNoCase(parent, system))
							if (auto overlay = overlayIn(*systemDir, game, kind))
								return overlay;
					}
				}

				if (auto overlay = overlayIn(setDir / "games", game, kind))
					return overlay;
			}

			// The system
			for (const fs::path& setDir : setDirs)
			{
				for (const std::string& system : systems)
				{
					for (const fs::path& parent : { setDir, setDir / "systems" })
					{
						if (auto overlay = overlayIn(parent, system, kind))
							return overlay;
					}
				}
			}

			return std::nullopt;
		}

		// The set's default.png, which Batocera sets draw for every system they have no picture of.
		std::optional<fs::path> defaultOverlay(const LaunchContext& ctx, const std::string& set, Kind kind)
		{
			for (const fs::path& setDir : setDirectories(ctx, set))
				if (auto overlay = overlayIn(setDir, "default", kind))
					return overlay;
			return std::nullopt;
		}

		// The first set with a picture for the game or its system; only then the first set's
		// default, so a generic default.png never hides a real bezel of a later set.
		std::optional<fs::path> firstOverlay(const LaunchContext& ctx, const std::vector<std::string>& sets, Kind kind)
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
		const std::string set = lower(value);

		if (set == "none")
			return std::nullopt;

		if (set.empty() || set == "auto")
		{
			// AUTO: the player's default sets first, then The Bezel Project as installed from
			// the content menu. A set without a matching overlay is skipped.
			if (scope == Scope::Standalone)
				return firstOverlay(ctx, { "default_standalone", "thebezelproject", "default", "default_unglazed" }, kind);

			return firstOverlay(ctx, { "default", "default_unglazed", "thebezelproject" }, kind);
		}

		// The chosen set, including its own default.png: the player picked it for every system
		if (auto overlay = specificOverlay(ctx, value, kind))
			return overlay;
		if (auto overlay = defaultOverlay(ctx, value, kind))
			return overlay;

		// A set may not cover every system: The Bezel Project ships GameCube but no Wii
		// assets. Fall back to the bundled standalone set so the system still gets a bezel.
		if (scope == Scope::Standalone)
			return firstOverlay(ctx, { "default_standalone", "default", "default_unglazed", "thebezelproject" }, kind);

		return std::nullopt;
	}
}   // namespace es::launcher::decorations
