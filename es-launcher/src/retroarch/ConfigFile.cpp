// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (LibretroConfig), Copyright (c) 2026 The Batocera Team.

#include "retroarch/ConfigFile.h"

#include "util/Files.h"
#include "utils/RustText.h"

#include <fstream>
#include <iterator>

namespace es::launcher::retroarch
{
	using Utils::RustText::view;

	ConfigFile::ConfigFile()
	    : ConfigFile(es_retroarch_parse({}))
	{
	}

	ConfigFile::ConfigFile(EsRetroArch* config)
	    : mConfig(config, es_retroarch_close)
	{
	}

	ConfigFile ConfigFile::load(const std::filesystem::path& path)
	{
		std::ifstream in(path, std::ios::binary);
		const std::string text((std::istreambuf_iterator<char>(in)), {});
		return ConfigFile(es_retroarch_parse(view(text)));
	}

	std::optional<std::string> ConfigFile::get(std::string_view key) const
	{
		EsText value{};
		if (!es_retroarch_get(mConfig.get(), view(key), &value))
			return std::nullopt;
		return Utils::RustText::text(value);
	}

	void ConfigFile::set(std::string_view key, std::string_view value)
	{
		es_retroarch_set(mConfig.get(), view(key), view(value));
	}

	void ConfigFile::remove(std::string_view key)
	{
		es_retroarch_remove(mConfig.get(), view(key));
	}

	void ConfigFile::removeStartingWith(std::string_view prefix)
	{
		es_retroarch_remove_starting_with(mConfig.get(), view(prefix));
	}

	size_t ConfigFile::size() const
	{
		return es_retroarch_count(mConfig.get());
	}

	std::string ConfigFile::toString() const
	{
		std::string text;
		es_retroarch_to_text(mConfig.get(), &text, Utils::RustText::append);
		return text;
	}

	void ConfigFile::save(const std::filesystem::path& path) const
	{
		util::writeFileAtomically(path, toString());
	}
}
