// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "util/YamlFile.h"

#include "es_rust.h"
#include "util/Files.h"
#include "utils/RustText.h"

#include <fstream>

namespace es::launcher::util
{
	using Utils::RustText::addItem;
	using Utils::RustText::append;
	using Utils::RustText::view;

	namespace
	{
		// A path as Rust reads it, valid as long as the texts of the path are
		class Keys
		{
		  public:
			explicit Keys(YamlFile::Path path)
			{
				for (std::string_view key : path)
					mKeys.push_back(view(key));
			}

			EsTexts path() const
			{
				return { mKeys.data(), mKeys.size() };
			}

		  private:
			std::vector<EsText> mKeys;
		};
	}   // namespace

	YamlFile::YamlFile()
	    : YamlFile(es_yaml_parse({}))
	{
	}

	YamlFile::YamlFile(EsYaml* yaml)
	    : mYaml(yaml, es_yaml_close)
	{
	}

	YamlFile YamlFile::load(const std::filesystem::path& path)
	{
		std::ifstream in(path, std::ios::binary);
		std::string text((std::istreambuf_iterator<char>(in)), {});
		return parse(text);
	}

	YamlFile YamlFile::parse(std::string_view text)
	{
		return YamlFile(es_yaml_parse(view(text)));
	}

	std::optional<std::string> YamlFile::get(Path path) const
	{
		std::string value;
		if (!es_yaml_get(mYaml.get(), Keys(path).path(), &value, append))
			return std::nullopt;
		return value;
	}

	std::vector<std::string> YamlFile::keys(Path path) const
	{
		std::vector<std::string> names;
		es_yaml_keys(mYaml.get(), Keys(path).path(), &names, addItem);
		return names;
	}

	void YamlFile::set(Path path, std::string_view value)
	{
		setRaw(path, quote(value));
	}

	void YamlFile::setRaw(Path path, std::string_view raw)
	{
		es_yaml_set_raw(mYaml.get(), Keys(path).path(), view(raw));
	}

	void YamlFile::addMap(Path path)
	{
		es_yaml_add_map(mYaml.get(), Keys(path).path());
	}

	void YamlFile::remove(Path path)
	{
		es_yaml_remove(mYaml.get(), Keys(path).path());
	}

	void YamlFile::save(const std::filesystem::path& path) const
	{
		writeFileAtomically(path, toString());
	}

	std::string YamlFile::toString() const
	{
		std::string text;
		es_yaml_to_text(mYaml.get(), &text, append);
		return text;
	}

	std::string YamlFile::quote(std::string_view value)
	{
		std::string text;
		es_yaml_quote(view(value), &text, append);
		return text;
	}
}   // namespace es::launcher::util
