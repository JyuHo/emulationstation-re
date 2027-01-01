// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

// The C++ code of es-launcher/src/Settings.cpp before the port to Rust.

#pragma once
#ifndef ES_REFERENCE_OLD_LAUNCHER_SETTINGS_H
#define ES_REFERENCE_OLD_LAUNCHER_SETTINGS_H

#include <charconv>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace es::launcher::reference::launcher_settings
{
	class Settings
	{
	  public:
		using Layer = std::map<std::string, std::string, std::less<>>;

		Settings() = default;
		Settings(Layer global, Layer system, Layer game)
		    : mGlobal(std::move(global)), mSystem(std::move(system)), mGame(std::move(game))
		{
		}

		std::optional<std::string> get(std::string_view key) const
		{
			for (const Layer* layer : { &mGame, &mSystem, &mGlobal })
			{
				if (auto value = lookup(*layer, key))
					return value;
			}
			return std::nullopt;
		}

		std::string getString(std::string_view key, std::string_view fallback = {}) const
		{
			auto value = get(key);
			return value ? *value : std::string(fallback);
		}

		bool getBool(std::string_view key, bool fallback = false) const
		{
			auto value = get(key);
			if (!value)
				return fallback;
			if (*value == "1" || *value == "true" || *value == "on" || *value == "yes")
				return true;
			if (*value == "0" || *value == "false" || *value == "off" || *value == "no")
				return false;
			return fallback;
		}

		int getInt(std::string_view key, int fallback = 0) const
		{
			auto value = get(key);
			if (!value)
				return fallback;

			int result = 0;
			const char* first = value->data();
			const char* last = first + value->size();
			auto [ptr, ec] = std::from_chars(first, last, result);
			if (ec != std::errc() || ptr != last)
				return fallback;
			return result;
		}

		bool isSet(std::string_view key) const
		{
			return get(key).has_value();
		}

		Layer withPrefix(std::string_view prefix) const
		{
			Layer result;

			// lowest priority first, so that the game overrides the system, which overrides the global
			for (const Layer* layer : { &mGlobal, &mSystem, &mGame })
			{
				for (auto it = layer->lower_bound(prefix); it != layer->end() && it->first.starts_with(prefix); ++it)
				{
					std::string key = it->first.substr(prefix.size());
					if (key.empty())
						continue;

					// like get(): "auto" or empty falls through to the lower layer
					if (!it->second.empty() && it->second != "auto")
						result[key] = it->second;
				}
			}

			return result;
		}

	  private:
		static std::optional<std::string> lookup(const Layer& layer, std::string_view key)
		{
			auto it = layer.find(key);
			if (it == layer.end() || it->second.empty() || it->second == "auto")
				return std::nullopt;
			return it->second;
		}

		Layer mGlobal;
		Layer mSystem;
		Layer mGame;
	};
}   // namespace es::launcher::reference::launcher_settings

#endif   // ES_REFERENCE_OLD_LAUNCHER_SETTINGS_H
