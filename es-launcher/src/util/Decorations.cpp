// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

// Bezel and decoration lookup for the standalone launchers. A decoration set is
// a directory of overlays for the games of a system; the bezel setting chooses
// one set by name or leaves it on auto, which walks the default sets in order.
// The lookup checks the game overlay first and falls back to the system one,
// and it understands both the flat The Bezel Project tree and its GameBezels
// variant. Folder and file names are matched without case so a theme installed
// with different capitalisation still works; the Mega Drive folders are also
// looked up under their Genesis name. The result is either a .png for an image
// overlay or the .cfg of a shader overlay, which the caller forwards to the
// window that draws the bezel.

#include "util/Decorations.h"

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

		std::string lower(std::string text)
		{
			std::ranges::transform(text, text.begin(), [](unsigned char c)
			    { return static_cast<char>(std::tolower(c)); });
			return text;
		}

		std::string trim(const std::string& text)
		{
			const size_t begin = text.find_first_not_of(" \t\r\n");
			if (begin == std::string::npos)
				return "";

			const size_t end = text.find_last_not_of(" \t\r\n");
			return text.substr(begin, end - begin + 1);
		}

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

		// The overlay of one decoration set for the game, then for its system.
		std::optional<fs::path> overlayForSet(const LaunchContext& ctx, const std::string& set, Kind kind)
		{
			// The Bezel Project names Mega Drive folders after the Genesis
			std::vector<std::string> systems = { ctx.game.system };
			if (ctx.game.system == "megadrive")
				systems.push_back("genesis");

			const std::string game = ctx.game.rom.stem().string();

			for (const fs::path& root : ctx.paths.decorations)
			{
				auto setDir = childNoCase(root, set);
				if (!setDir)
					continue;

				for (const std::string& system : systems)
				{
					for (const fs::path& parent : { *setDir, *setDir / "games", *setDir / "GameBezels" })
					{
						if (auto systemDir = childNoCase(parent, system))
							if (auto overlay = overlayIn(*systemDir, game, kind))
								return overlay;
					}
				}

				for (const std::string& system : systems)
				{
					for (const fs::path& parent : { *setDir, *setDir / "systems" })
					{
						if (auto overlay = overlayIn(parent, system, kind))
							return overlay;
					}
				}
			}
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
			{
				for (const char* fallback : { "default_standalone", "thebezelproject", "default", "default_unglazed" })
					if (auto overlay = overlayForSet(ctx, fallback, kind))
						return overlay;
			}
			else
			{
				for (const char* fallback : { "default", "default_unglazed", "thebezelproject" })
					if (auto overlay = overlayForSet(ctx, fallback, kind))
						return overlay;
			}

			return std::nullopt;
		}

		if (auto overlay = overlayForSet(ctx, value, kind))
			return overlay;

		// A set may not cover every system: The Bezel Project ships GameCube but no Wii
		// assets. Fall back to the bundled standalone set so the system still gets a bezel.
		if (scope == Scope::Standalone)
		{
			for (const char* fallback : { "default_standalone", "default", "default_unglazed", "thebezelproject" })
				if (auto overlay = overlayForSet(ctx, fallback, kind))
					return overlay;
		}

		return std::nullopt;
	}
}   // namespace es::launcher::decorations
