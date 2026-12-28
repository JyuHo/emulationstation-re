#pragma once
#ifndef ES_REFERENCE_OLD_WEB_GAMES_H
#define ES_REFERENCE_OLD_WEB_GAMES_H

// The C++ code of HttpApi that es-utils/src/web_games.rs replaced: getFileDataJson, ImportFromJson and the part of
// ImportMedia that chooses the extension. The game of the test is a list of fields.

#include "es_rust.h"
#include "utils/JsonDocument.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace old_web
{
	struct Field
	{
		int id;
		std::string key;
		bool isPath;
	};

	inline std::vector<Field> allFields()
	{
		std::vector<Field> fields;
		EsMetadataField field{};
		for (size_t i = 0; es_metadata_field(i, &field); i++)
			fields.push_back({ field.id, Utils::RustText::text(field.key), field.kind == es_metadata_kind(es_metadata_find(Utils::RustText::view("image"))) });
		return fields;
	}

	struct Game
	{
		std::string id;
		std::string path;
		std::string name;
		std::string system;
		std::string source;
		std::map<int, std::string> values;
	};

	inline void getFileDataJson(const Utils::Json::Value& json, const Game& game, const std::vector<Field>& fields, bool localpaths)
	{
		json.getOrAdd("id").setText(game.id);
		json.getOrAdd("path").setText(game.path);
		json.getOrAdd("name").setText(game.name);
		json.getOrAdd("systemName").setText(game.system);

		for (const auto& mdd : fields)
		{
			if (mdd.key == "name")
				continue;

			const auto found = game.values.find(mdd.id);
			std::string value = found == game.values.cend() ? "" : found->second;
			if (!value.empty())
			{
				if (mdd.isPath && !localpaths)
					value = "/systems/" + game.source + "/games/" + game.id + "/media/" + mdd.key;

				json.getOrAdd(mdd.key == "id" ? "scraperId" : mdd.key).setText(value);
			}
		}
	}

	// The fields and their new values
	inline std::vector<std::pair<int, std::string>> importFromJson(const std::string& json, const std::vector<Field>& fields)
	{
		std::vector<std::pair<int, std::string>> values;
		Utils::Json::Document doc;
		if (!doc.parse(json))
			return values;

		for (const auto& mdd : fields)
		{
			if (mdd.isPath)
				continue;

			const std::string key = mdd.key == "id" ? "scraperId" : mdd.key;
			const Utils::Json::Value value = doc.root()[key];
			if (value.isText())
				values.emplace_back(mdd.id, value.text());
		}
		return values;
	}

	// The field and the extension, or -1
	inline std::pair<int, std::string> media(const std::string& mediaType, const std::string& contentType, const std::vector<Field>& fields)
	{
		const std::pair<int, std::string> none = { -1, "" };
		std::string extension;
		if (Utils::String::startsWith(contentType, "image/"))
		{
			extension = "." + contentType.substr(6);
			if (extension == ".jpeg")
				extension = ".jpg";
			else if (extension == ".svg+xml")
				extension = ".svg";
		}
		else if (Utils::String::startsWith(contentType, "video/"))
		{
			extension = "." + contentType.substr(6);
			if (extension == ".quicktime")
				extension = ".mov";
		}
		else if (Utils::String::startsWith(contentType, "application/"))
			extension = "." + contentType.substr(12);
		else
			return none;

		for (const auto& mdd : fields)
		{
			if (mdd.key != mediaType || !mdd.isPath)
				continue;

			if (mdd.key == "video")
			{
				if (extension != ".mp4" && extension != ".avi" && extension != ".mkv" && extension != ".webm")
					return none;
			}
			else if (mdd.key == "manual" || mdd.key == "magazine")
			{
				if (extension != ".pdf" && extension != ".cbz")
					return none;
			}
			else if (mdd.key == "map")
			{
				if (extension != ".jpg" && extension != ".png" && extension != ".gif" && extension != ".pdf" && extension != ".cbz")
					return none;
			}
			else if (extension != ".jpg" && extension != ".png" && extension != ".gif")
				return none;

			return { mdd.id, extension };
		}

		return none;
	}
}   // namespace old_web

#endif   // ES_REFERENCE_OLD_WEB_GAMES_H
