// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "es-launcher/Settings.h"

#include "es_rust_launcher_settings.h"
#include "utils/RustText.h"

#include <vector>

namespace es::launcher
{
	namespace
	{
		using Utils::RustText::append;
		using Utils::RustText::text;
		using Utils::RustText::view;

		// The layers of Settings as Rust reads them, valid for the duration of the call.
		class Layers
		{
		  public:
			explicit Layers(const Settings& settings)
			{
				fill(mGlobal, settings.global());
				fill(mSystem, settings.system());
				fill(mGame, settings.game());
				mLayers.global = { mGlobal.data(), mGlobal.size() };
				mLayers.system = { mSystem.data(), mSystem.size() };
				mLayers.game = { mGame.data(), mGame.size() };
			}

			Layers(const Layers&) = delete;
			Layers& operator=(const Layers&) = delete;

			const EsLauncherSettingsLayers* get() const
			{
				return &mLayers;
			}

		  private:
			static void fill(std::vector<EsLauncherSetting>& items, const Settings::Layer& layer)
			{
				items.reserve(layer.size());
				for (const auto& [key, value] : layer)
					items.push_back({ view(key), view(value) });
			}

			std::vector<EsLauncherSetting> mGlobal;
			std::vector<EsLauncherSetting> mSystem;
			std::vector<EsLauncherSetting> mGame;
			EsLauncherSettingsLayers mLayers{};
		};
	}   // namespace

	Settings::Settings(Layer global, Layer system, Layer game)
	    : mGlobal(std::move(global)), mSystem(std::move(system)), mGame(std::move(game))
	{
	}

	std::optional<std::string> Settings::get(std::string_view key) const
	{
		const Layers layers(*this);
		std::string value;
		if (!es_launcher_settings_get(layers.get(), view(key), &value, append))
			return std::nullopt;
		return value;
	}

	Settings::Layer Settings::withPrefix(std::string_view prefix) const
	{
		const Layers layers(*this);
		Layer result;
		es_launcher_settings_prefix(layers.get(), view(prefix), &result,
		    [](void* out, EsText key, EsText value) noexcept
		    {
			    static_cast<Layer*>(out)->insert_or_assign(text(key), text(value));
		    });
		return result;
	}

	std::string Settings::getString(std::string_view key, std::string_view fallback) const
	{
		auto value = get(key);
		return value ? *value : std::string(fallback);
	}

	bool Settings::getBool(std::string_view key, bool fallback) const
	{
		const Layers layers(*this);
		return es_launcher_settings_bool(layers.get(), view(key), fallback);
	}

	int Settings::getInt(std::string_view key, int fallback) const
	{
		const Layers layers(*this);
		return es_launcher_settings_int(layers.get(), view(key), fallback);
	}
}   // namespace es::launcher
