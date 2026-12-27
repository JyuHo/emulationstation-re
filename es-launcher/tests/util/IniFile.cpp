// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "util/IniFile.h"

#include "es_rust.h"
#include "util/Files.h"
#include "utils/RustText.h"

#include <fstream>

namespace es::launcher::util
{
	namespace fs = std::filesystem;
	using Utils::RustText::append;
	using Utils::RustText::view;

	IniFile::IniFile()
	    : IniFile(es_ini_parse({}))
	{
	}

	IniFile::IniFile(EsIni* ini)
	    : mIni(ini, es_ini_close)
	{
	}

	IniFile IniFile::load(const fs::path& path)
	{
		std::ifstream in(path, std::ios::binary);
		std::string text((std::istreambuf_iterator<char>(in)), {});
		return parse(text);
	}

	IniFile IniFile::parse(std::string_view text)
	{
		return IniFile(es_ini_parse(view(text)));
	}

	std::optional<std::string> IniFile::get(std::string_view section, std::string_view key) const
	{
		EsText value{};
		if (!es_ini_get(mIni.get(), view(section), view(key), &value))
			return std::nullopt;
		return Utils::RustText::text(value);
	}

	bool IniFile::hasSection(std::string_view section) const
	{
		return es_ini_has_section(mIni.get(), view(section));
	}

	std::vector<std::pair<std::string, std::string>> IniFile::entries(std::string_view section) const
	{
		std::vector<std::string> texts;   // a key, its value, the next key...
		es_ini_entries(mIni.get(), view(section), &texts, Utils::RustText::addItem);

		std::vector<std::pair<std::string, std::string>> result;
		for (size_t i = 0; i + 1 < texts.size(); i += 2)
			result.emplace_back(std::move(texts[i]), std::move(texts[i + 1]));
		return result;
	}

	void IniFile::addSection(std::string_view section)
	{
		es_ini_add_section(mIni.get(), view(section));
	}

	void IniFile::set(std::string_view section, std::string_view key, std::string_view value)
	{
		es_ini_set(mIni.get(), view(section), view(key), view(value));
	}

	void IniFile::remove(std::string_view section, std::string_view key)
	{
		es_ini_remove(mIni.get(), view(section), view(key));
	}

	void IniFile::removeSection(std::string_view section)
	{
		es_ini_remove_section(mIni.get(), view(section));
	}

	void IniFile::setSeparator(std::string_view separator)
	{
		es_ini_set_separator(mIni.get(), view(separator));
	}

	std::string IniFile::toString() const
	{
		std::string text;
		es_ini_to_text(mIni.get(), &text, append);
		return text;
	}

	void IniFile::save(const fs::path& path) const
	{
		writeFileAtomically(path, toString());
	}

	std::string tomlString(std::string_view value)
	{
		std::string quoted = "\"";
		for (char c : value)
		{
			if (c == '"' || c == '\\')
				quoted += '\\';
			quoted += c;
		}
		return quoted + "\"";
	}
}   // namespace es::launcher::util
