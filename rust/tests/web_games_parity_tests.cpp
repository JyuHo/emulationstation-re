// Describes the same games for the web API, and reads the same answers of a client, with the Rust code and with the C++
// code that it replaced (reference/OldWebGames.h), then compares. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_web_games.h"
#include "reference/OldWebGames.h"

#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

namespace
{
	using Utils::RustText::view;

	std::mt19937_64 generator(20261232);   // always the same data, so a failure can be reproduced
	size_t failures = 0;

	size_t below(size_t count)
	{
		return generator() % count;
	}

	std::string text()
	{
		static const std::vector<std::string> PIECES = { "Game", " ", "\"", "\\", "/", "l'été", "ドラゴン", "\n", "\t", "\x01", "\xFF", "7", "true", "<&>" };
		std::string text;
		for (size_t count = below(5); count > 0; count--)
			text += PIECES[below(PIECES.size())];
		return text;
	}

	void check(bool isSame, const char* what, const std::string& of)
	{
		if (!isSame && ++failures <= 10)
			printf("%s: %s\n", what, of.c_str());
	}

	old_web::Game randomGame(const std::vector<old_web::Field>& fields)
	{
		old_web::Game game = { std::to_string(generator()), "/roms/" + text(), text(), text(), text(), {} };
		for (const auto& field : fields)
			if (below(3) == 0)
				game.values[field.id] = text();
		return game;
	}

	void add(EsWebGames* games, const old_web::Game& game, bool hasPaths)
	{
		const EsWebGame described = { view(game.id), view(game.path), view(game.name), view(game.system), view(game.source) };
		es_web_games_add(games, &described, hasPaths, &game, [](const void* of, uint8_t field, void* out, EsAppend append) noexcept
		    {
			const auto& values = static_cast<const old_web::Game*>(of)->values;
			const auto found = values.find(field);
			if (found != values.cend())
				append(out, view(found->second).data, found->second.size()); });
	}

	std::string finish(EsWebGames* games)
	{
		std::string json;
		es_web_games_finish(games, &json, Utils::RustText::append);
		return json;
	}

	void compareDescriptions(const std::vector<old_web::Field>& fields)
	{
		const bool hasPaths = below(2) == 0;
		const auto game = randomGame(fields);
		Utils::Json::Document one;
		old_web::getFileDataJson(one.root(), game, fields, hasPaths);
		EsWebGames* games = es_web_games_new(false);
		add(games, game, hasPaths);
		check(finish(games) == one.toString(4), "game", one.toString(4));

		Utils::Json::Document list;
		list.root().setArray();
		games = es_web_games_new(true);
		for (size_t count = below(4); count > 0; count--)
		{
			const auto other = randomGame(fields);
			old_web::getFileDataJson(list.root().append(), other, fields, false);
			add(games, other, false);
		}
		check(finish(games) == list.toString(4), "list", list.toString(4));
	}

	void compareImports(const std::vector<old_web::Field>& fields)
	{
		Utils::Json::Document doc;
		if (below(20) == 0)
			doc.root().setArray();
		else
			for (const auto& field : fields)
			{
				const auto kind = below(8);
				const auto value = kind < 4 ? doc.root().getOrAdd(below(20) == 0 ? "scraperId" : field.key) : doc.root();
				if (kind < 2)
					value.setText(text());
				else if (kind == 2)
					value.setBoolean(true);
				else if (kind == 3)
					value.setInteger(7);
			}
		std::string json = doc.toString(4);
		if (below(10) == 0)
			json.resize(below(json.size() + 1));

		std::vector<std::pair<int, std::string>> values;
		es_web_game_read(view(json), &values, [](void* out, uint8_t field, EsText value) noexcept
		    { static_cast<std::vector<std::pair<int, std::string>>*>(out)->emplace_back(field, Utils::RustText::text(value)); });
		check(values == old_web::importFromJson(json, fields), "import", json);
	}

	void compareMedias(const std::vector<old_web::Field>& fields)
	{
		std::vector<std::string> keys = { "", "none" };
		for (const auto& field : fields)
			keys.push_back(field.key);

		for (const auto& key : keys)
			for (const std::string group : { "image/", "video/", "application/", "text/", "image", "", "images/", "IMAGE/" })
				for (const std::string kind : { "jpeg", "jpg", "png", "gif", "svg+xml", "webp", "mp4", "avi", "mkv", "webm", "quicktime", "mov", "pdf", "cbz", "", "PNG", "png/a" })
				{
					std::string extension;
					const int field = es_web_game_media(view(key), view(group + kind), &extension, Utils::RustText::append);
					check(std::pair(field, extension) == old_web::media(key, group + kind, fields), "media", key + " " + group + kind);
				}
	}
}   // namespace

int main()
{
	const auto fields = old_web::allFields();
	for (int i = 0; i < 20000; i++)
	{
		compareDescriptions(fields);
		compareImports(fields);
	}
	compareMedias(fields);

	printf("%zu fields, 20000 games, lists and answers of a client, %zu different\n", fields.size(), failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
