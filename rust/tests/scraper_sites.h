#pragma once
// Made-up answers of the sites that the scrapers ask, for scraper_scenario.cpp
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <random>
#include <string>
#include <utility>

namespace ScraperSites
{
	struct Reply
	{
		int status = 200;
		std::string body;
		std::string type = "application/json";
		std::string retryAfter;   // Retry-After header, empty = absent
	};

	inline Reply answer(std::uint64_t story, const std::string& host, const std::string& target, const std::string& posted, int times);

	namespace detail
	{
		inline bool oneIn(std::mt19937_64& g, std::uint64_t count)
		{
			return g() % count == 0;
		}

		inline std::string pick(std::mt19937_64& g, std::initializer_list<const char*> list)
		{
			return list.begin()[g() % list.size()];
		}

		inline int pickInt(std::mt19937_64& g, std::initializer_list<int> list)
		{
			return list.begin()[g() % list.size()];
		}

		inline std::uint64_t fnv1a(std::uint64_t hash, const std::string& text)
		{
			for (unsigned char c : text)
			{
				hash ^= c;
				hash *= 0x100000001b3ULL;
			}
			return hash;
		}

		inline std::uint64_t makeSeed(std::uint64_t story, const std::string& host, const std::string& target, const std::string& posted)
		{
			std::uint64_t hash = 0xcbf29ce484222325ULL;
			hash = fnv1a(hash, std::to_string(story));
			hash = fnv1a(hash, host);
			hash = fnv1a(hash, target);
			hash = fnv1a(hash, posted);
			return hash;
		}

		inline std::string quoted(const std::string& text)
		{
			return "\"" + text + "\"";
		}

		inline std::string object(const std::string& fields)
		{
			return "{" + fields + "\"end\":0}";
		}

		inline std::string field(std::mt19937_64& g, const std::string& name, const std::string& value)
		{
			if (oneIn(g, 25))
				return "";
			return quoted(name) + ":" + (oneIn(g, 40) ? pick(g, { "null", "7", "\"x\"", "[]", "{}", "[null]", "[{}]", "true", "-1", "1.5", "5000000000" }) : value) + ",";
		}

		template <typename Item>
		inline std::string list(std::mt19937_64& g, std::size_t most, Item item)
		{
			std::string out;
			const std::size_t count = static_cast<std::size_t>(g() % (most + 1));
			for (std::size_t i = 0; i < count; ++i)
				out += (out.empty() ? "" : ",") + item();
			return "[" + out + "]";
		}

		inline std::string damaged(std::mt19937_64& g, std::string text)
		{
			if (oneIn(g, 25) && !text.empty())
				text.erase(static_cast<std::size_t>(g() % text.size()), 1);
			return text;
		}

		inline Reply errorReply(std::mt19937_64& g)
		{
			Reply reply;
			reply.status = pickInt(g, { 404, 404, 404, 500, 500, 500, 401, 403, 430, 431, 423, 426 });
			switch (g() % 3)
			{
			case 0:
				reply.type = "text/plain";
				reply.body = pick(g, { "Not found", "Internal error", "Forbidden", "Unauthorized", "Unavailable" });
				break;
			case 1:
				reply.type = "text/html";
				reply.body = "<html><body>" + pick(g, { "Something went wrong", "Page not found", "Too many requests", "" }) + "</body></html>";
				break;
			default:
				reply.type = "application/json";
				reply.body = pick(g, { "{\"code\":404,\"message\":\"Not Found\"}", "{\"code\":500,\"message\":\"Server error\"}", "{\"status\":\"error\"}" });
				break;
			}
			return reply;
		}

		inline Reply lightBody(std::mt19937_64& g, std::string body, const std::string& type)
		{
			Reply reply;
			reply.type = type;
			if (oneIn(g, 15))
				return errorReply(g);
			reply.body = std::move(body);
			return reply;
		}

		inline Reply heavyBody(std::mt19937_64& g, std::string body, const std::string& type, int times)
		{
			Reply reply;
			reply.type = type;
			if (oneIn(g, 12))
				return errorReply(g);
			if (times == 0 && oneIn(g, 12))
			{
				reply.status = 429;
				reply.retryAfter = pick(g, { "0", "0", "1", "" });
				reply.body = "{}";
				return reply;
			}
			if (oneIn(g, 40))
				body.clear();
			if (oneIn(g, 25))
				body = damaged(g, std::move(body));
			reply.body = std::move(body);
			return reply;
		}

		inline std::string namePool(std::mt19937_64& g)
		{
			return pick(g, { "Sonic", "Super Mario", "Street Fighter II", "Pac-Man", "Tetris", "Final Fantasy", "Zelda", "Contra", "Metal Slug", "Out Run", "R-Type", "Galaga" });
		}

		inline std::string lower(std::string text)
		{
			for (char& c : text)
				if (c >= 'A' && c <= 'Z')
					c = static_cast<char>(c - 'A' + 'a');
			return text;
		}

		inline bool isHex(char c)
		{
			return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
		}

		inline int hexValue(char c)
		{
			if (c >= '0' && c <= '9')
				return c - '0';
			if (c >= 'a' && c <= 'f')
				return c - 'a' + 10;
			return c - 'A' + 10;
		}

		inline std::string urlDecode(const std::string& text)
		{
			std::string out;
			out.reserve(text.size());
			for (std::size_t i = 0; i < text.size(); ++i)
			{
				if (text[i] == '%' && i + 2 < text.size() && isHex(text[i + 1]) && isHex(text[i + 2]))
				{
					out.push_back(static_cast<char>((hexValue(text[i + 1]) << 4) | hexValue(text[i + 2])));
					i += 2;
				}
				else if (text[i] == '+')
					out.push_back(' ');
				else
					out.push_back(text[i]);
			}
			return out;
		}

		inline std::string queryValue(const std::string& target, const std::string& key)
		{
			const std::size_t question = target.find('?');
			if (question == std::string::npos)
				return "";
			std::size_t start = question + 1;
			while (start <= target.size())
			{
				std::size_t end = target.find('&', start);
				if (end == std::string::npos)
					end = target.size();
				const std::string part = target.substr(start, end - start);
				const std::size_t eq = part.find('=');
				const std::string name = urlDecode(eq == std::string::npos ? part : part.substr(0, eq));
				if (name == key)
					return urlDecode(eq == std::string::npos ? std::string() : part.substr(eq + 1));
				start = end + 1;
			}
			return "";
		}

		inline std::string cleanName(const std::string& text)
		{
			std::string out;
			for (unsigned char c : text)
			{
				const bool safe = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '\'' || c == '_' || c == '.' || c == ':';
				if (safe)
					out.push_back(static_cast<char>(c));
			}
			std::size_t lead = 0;
			while (lead < out.size() && out[lead] == ' ')
				++lead;
			out = out.substr(lead);
			while (!out.empty() && (out.back() == ' ' || out.back() == '-' || out.back() == '.'))
				out.pop_back();
			return out;
		}

		inline std::string searchedText(const std::string& target, const std::string& posted)
		{
			for (const char* key : { "recherche", "romnom", "search", "medias__description", "term", "game_name", "name" })
			{
				const std::string found = queryValue(target, key);
				if (!found.empty())
					return cleanName(found);
			}
			const std::string autocomplete = "/search/autocomplete/";
			const std::size_t at = target.find(autocomplete);
			if (at != std::string::npos)
				return cleanName(urlDecode(target.substr(at + autocomplete.size())));
			const std::string needle = "search \"";
			const std::size_t from = posted.find(needle);
			if (from != std::string::npos)
			{
				const std::size_t to = posted.find('"', from + needle.size());
				if (to != std::string::npos)
					return cleanName(posted.substr(from + needle.size(), to - from - needle.size()));
			}
			return "";
		}

		// A picture with two colours: small in memory, and easy to compare
		inline std::string bmp(std::mt19937_64& g)
		{
			const std::uint32_t width = 8u + static_cast<std::uint32_t>(g() % 300u);
			const std::uint32_t height = 8u + static_cast<std::uint32_t>(g() % 300u);
			const std::uint32_t rowSize = (width * 3u + 3u) & ~3u;
			const std::uint32_t pixels = rowSize * height;
			const char colour = static_cast<char>(g() & 0xFFu);
			std::string out = "BM";
			const auto put = [&out](std::uint32_t value, int bytes)
			{
				for (int i = 0; i < bytes; ++i)
					out.push_back(static_cast<char>((value >> (8 * i)) & 0xFFu));
			};
			for (const std::uint32_t value : { 54u + pixels, 0u, 54u, 40u, width, height })
				put(value, 4);
			put(1, 2);
			put(24, 2);
			for (const std::uint32_t value : { 0u, pixels, 2835u, 2835u, 0u, 0u })
				put(value, 4);
			out.append(pixels / 2, colour);
			out.append(pixels - pixels / 2, '\0');
			return out;
		}

		inline std::string extension(const std::string& target)
		{
			const std::string path = target.substr(0, target.find('?'));
			const std::size_t slash = path.find_last_of('/');
			const std::size_t dot = path.find_last_of('.');
			if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
				return "";
			return lower(path.substr(dot));
		}

		inline bool isImageExt(const std::string& ext)
		{
			return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".jpe" || ext == ".webp" || ext == ".gif" || ext == ".bmp" || ext == ".ico";
		}

		inline std::string imageType(const std::string& ext)
		{
			if (ext == ".png")
				return "image/png";
			if (ext == ".jpg" || ext == ".jpeg" || ext == ".jpe")
				return "image/jpeg";
			if (ext == ".bmp")
				return "image/bmp";
			if (ext == ".webp")
				return "image/webp";
			if (ext == ".gif")
				return "image/gif";
			if (ext == ".ico")
				return "image/x-icon";
			return "image/png";
		}

		inline std::string otherType(const std::string& ext)
		{
			if (ext == ".mp4")
				return "video/mp4";
			if (ext == ".pdf")
				return "application/pdf";
			if (ext == ".txt")
				return "text/plain";
			return "application/octet-stream";
		}

		inline Reply fileReply(std::mt19937_64& g, const std::string& target, int times)
		{
			Reply reply;
			const std::string ext = extension(target);
			// The ones of ScreenScraper are made by a page
			const bool isPicture = isImageExt(ext) || (ext == ".php" && target.find("media=video") == std::string::npos);
			if (isPicture)
			{
				reply.body = bmp(g);
				reply.type = oneIn(g, 6) ? pick(g, { "image/gif", "image/webp; charset=utf-8", "IMAGE/BMP", "image/svg+xml", "text/html" }) : imageType(ext);
			}
			else
			{
				reply.body = pick(g, { "a small file", "ok", "data", "placeholder" });
				reply.type = ext == ".php" ? "video/mp4" : otherType(ext);
			}
			if (oneIn(g, 20))
				reply.body = pick(g, { "", "not a picture" });
			if (times == 0 && oneIn(g, 15))
				return { 429, "", "text/plain", pick(g, { "0", "1", "" }) };
			return oneIn(g, 30) ? errorReply(g) : reply;
		}

		// The name of a region or of a language, or none
		inline std::string xmlAttribute(std::mt19937_64& g, const std::string& name, const std::string& value)
		{
			return oneIn(g, 12) ? "" : " " + name + "=\"" + value + "\"";
		}

		inline std::string xmlRegion(std::mt19937_64& g)
		{
			return pick(g, { "wor", "us", "eu", "jp", "ss", "fr", "cus", "" });
		}

		template <typename Item>
		inline std::string xmlList(std::mt19937_64& g, const std::string& name, std::size_t most, Item item)
		{
			if (oneIn(g, 10))
				return "";
			std::string xml = "<" + name + ">";
			for (std::size_t count = static_cast<std::size_t>(g() % (most + 1)); count > 0; --count)
				xml += item();
			return xml + "</" + name + ">";
		}

		inline std::string screenScraperMedia(std::mt19937_64& g)
		{
			const std::string type = pick(g, { "ss", "ss", "sstitle", "box-2D", "box-2D", "box-3D", "box-2D-back", "wheel", "wheel-hd", "wheel-steel", "screenmarquee", "video", "video-normalized", "mixrbv1", "mixrbv2", "manuel", "maps", "fanart", "bezel-16-9" });
			const std::string region = xmlRegion(g);
			const bool isVideo = type.find("video") == 0;
			const std::string format = isVideo ? "mp4" : type == "manuel" ? "pdf"
			                                                              : pick(g, { "png", "png", "jpg" });
			std::string url = "https://neoclone.screenscraper.fr/api2/mediaJeu.php?devid=someone&amp;jeuid=" + std::to_string(1 + g() % 99) + "&amp;systemeid=4&amp;media=" + type + "(" + region + ")";
			if (oneIn(g, 3))
				url = "#screenscraperserveur#medias/4/" + std::to_string(1 + g() % 99) + "/" + pick(g, { "a file.", "ss(us)." }) + format;
			else if (oneIn(g, 20))
				url = pick(g, { "", "https://x/?jeuid=&amp;systemeid=2&amp;media=ss", "https://x/?jeuid=3&amp;systemeid=2&amp;media=wheel(" });
			return "<media" + xmlAttribute(g, "type", type) + xmlAttribute(g, "region", region) + xmlAttribute(g, "format", format) + ">" + url + "</media>";
		}

		inline std::string screenScraperGame(std::mt19937_64& g, const std::string& name)
		{
			std::string xml = "<jeu" + xmlAttribute(g, "id", pick(g, { "12", "345", "", "a" })) + ">";
			xml += xmlList(g, "noms", 4, [&g, &name]
			    { return "<nom" + xmlAttribute(g, "region", xmlRegion(g)) + ">" + (oneIn(g, 4) ? namePool(g) : name) + "</nom>"; });
			xml += xmlList(g, "synopsis", 3, [&g]
			    { return "<synopsis" + xmlAttribute(g, "langue", pick(g, { "en", "fr", "de", "ja", "wor" })) + ">" + pick(g, { "A classic game.", "", "A &amp;quot;b&amp;quot; &amp;amp;lt; &amp;#39;c", "Un jeu d\xC3\xA9j\xC3\xA0 vu" }) + "</synopsis>"; });
			xml += xmlList(g, "genres", 4, [&g]
			    { return "<genre" + xmlAttribute(g, "principale", pick(g, { "0", "1" })) + xmlAttribute(g, "langue", pick(g, { "en", "en", "fr" })) + ">" + pick(g, { "Action", "Platform", "Sports / Racing", "Shooter", "Adult", "Unknown" }) + "</genre>"; });
			xml += xmlList(g, "familles", 2, [&g]
			    { return "<famille" + xmlAttribute(g, "principale", pick(g, { "0", "1" })) + xmlAttribute(g, "langue", pick(g, { "en", "fr" })) + ">" + namePool(g) + "</famille>"; });
			xml += xmlList(g, "dates", 3, [&g]
			    { return "<date" + xmlAttribute(g, "region", xmlRegion(g)) + ">" + pick(g, { "1994", "1994-03", "1994-03-19", "" }) + "</date>"; });
			for (const char* field : { "developpeur", "editeur", "joueurs", "note" })
				if (!oneIn(g, 4))
					xml += "<" + std::string(field) + ">" + pick(g, { "1", "2-4", "15", "20", "Sega&amp;nbsp;Europe", "" }) + "</" + field + ">";
			if (oneIn(g, 3))
				xml += "<sp2kcfg>" + pick(g, { "", "0:up = up\n0:a = space", "nothing" }) + "</sp2kcfg>";
			if (!oneIn(g, 4))
				xml += "<systeme" + xmlAttribute(g, "id", pick(g, { "75", "4", "142", "x" })) + ">A system</systeme>";
			return xml + xmlList(g, "medias", 16, [&g]
			                 { return screenScraperMedia(g); }) +
			    "</jeu>";
		}

		inline std::string screenScraperXml(std::mt19937_64& g, const std::string& searched)
		{
			std::string games;
			for (std::size_t count = oneIn(g, 6) ? 0 : 1 + static_cast<std::size_t>(g() % 2); count > 0; --count)
				games += screenScraperGame(g, searched.empty() ? namePool(g) : searched);
			if (oneIn(g, 2))
				games = "<jeux>" + games + "</jeux>";
			if (oneIn(g, 40))
				return "The maximum threads per minute reached";
			return "<?xml version=\"1.0\"?><Data><ssuser><maxthreads>2</maxthreads></ssuser>" + games + "</Data>";
		}

		inline std::string gamesDbPage(std::mt19937_64& g, const std::string& searched)
		{
			std::string games;
			const std::size_t count = 1 + static_cast<std::size_t>(g() % 3);
			for (std::size_t i = 0; i < count; ++i)
			{
				const std::string nameValue = i == 0 && !searched.empty() ? searched : namePool(g);
				games += (i == 0 ? "" : ",") + object(field(g, "id", std::to_string(1 + g() % 4)) + field(g, "game_title", quoted(nameValue)) + field(g, "overview", quoted(pick(g, { "A classic game.", "Text.\\r\\nMore.", "", "A loved game." }))) + field(g, "release_date", pick(g, { "\"1994-03-19\"", "\"\"", "null" })) + field(g, "players", pick(g, { "1", "2", "null" })) + field(g, "developers", list(g, 3, [&g]
				                                                                                                                                                                                                                                                                                                                                                                                                  { return std::to_string(1 + g() % 4); })) +
				                                   field(g, "publishers", list(g, 2, [&g]
				                                                              { return std::to_string(1 + g() % 4); })) +
				                                   field(g, "genres", pick(g, { "null", "[1,2]", "[3]", "[2]" })));
			}
			std::string covers;
			for (std::size_t i = 1; i <= 4; ++i)
			{
				const auto cover = [&g]
				{
					return object(field(g, "type", quoted("boxart")) + field(g, "side", quoted("front")) + field(g, "filename", quoted(pick(g, { "a.jpg", "b.png", "c.jpg" }))));
				};
				covers += (i == 1 ? "" : ",") + field(g, std::to_string(i), list(g, 2, cover));
			}
			const std::string boxart = object(field(g, "base_url", object(field(g, "thumb", quoted("https://cdn.thegamesdb.net/images/thumb/")))) + field(g, "data", object(covers)));
			return object(field(g, "data", object(field(g, "games", "[" + games + "]")))) + field(g, "include", object(field(g, "boxart", boxart)));
		}

		inline std::string gamesDbImages(std::mt19937_64& g, const std::string& target)
		{
			const std::string gameId = queryValue(target, "games_id");
			const auto picture = [&g]
			{
				return object(field(g, "type", quoted(pick(g, { "boxart", "fanart", "clearlogo", "screenshot", "titlescreen" }))) + field(g, "side", pick(g, { "\"front\"", "\"back\"", "null" })) + field(g, "filename", quoted(pick(g, { "a.jpg", "b.png", "d.jpg" }))));
			};
			return object(field(g, "data", object(field(g, "base_url", object(field(g, "medium", quoted("https://cdn.thegamesdb.net/images/medium/")) + field(g, "large", quoted("https://cdn.thegamesdb.net/images/large/")))) + field(g, "images", object(field(g, gameId, list(g, 5, picture)))))));
		}

		inline std::string gamesDbNames(std::mt19937_64& g, const std::string& resource)
		{
			const bool isGenres = resource == "genres";
			std::string entries;
			for (const char* number : { "1", "2", "3" })
				entries += (entries.empty() ? "" : ",") + field(g, number, object(field(g, "id", number) + field(g, "name", quoted(isGenres ? pick(g, { "Action", "Platform", "Sport", "Shooter", "Racing" }) : pick(g, { "Capcom", "Sega", "Nintendo", "Konami" })))));
			return object(field(g, "data", object(field(g, resource, object(entries)))));
		}

		inline std::string hfsGame(std::mt19937_64& g, const std::string& searched, bool first)
		{
			const std::string nameValue = first && !searched.empty() ? searched : namePool(g);
			std::string fields;
			for (const char* key : { "name_fr", "name_en", "description_fr", "description_en" })
				if (!oneIn(g, 3))
					fields += field(g, key, quoted(key[0] == 'n' ? nameValue : pick(g, { "A great game.", "Fun for everyone.", "", "Text.\\r\\nMore." })));
			fields += field(g, "system", object(field(g, "id", pick(g, { "29794", "7", "0", "1" }))));
			const auto detail = [&g]
			{
				return object(field(g, "name", quoted(pick(g, { "genre", "players", "editor", "developer", "manufacturer", "system", "other" }))) + field(g, "value", quoted(pick(g, { "Action", "2 joueurs", "1 joueur", "+ de 4 joueurs", "", "Sega", "\\u00c9diteur" }))));
			};
			fields += field(g, "metadata", list(g, 5, detail));
			const auto media = [&g]
			{
				const std::string type = pick(g, { "screenshot", "screenshot", "cover2d", "cover2d", "cover3d", "artwork", "logo", "wheel", "video", "manual", "wallpaper" });
				return object(field(g, "type", quoted(type)) + field(g, "file", quoted("https://cdn.hfsplay.fr/medias/" + std::to_string(g() % 1000) + ".png")) + (oneIn(g, 2) ? field(g, "description", quoted(pick(g, { "in game", "title", "front", "back", "Flyer" }))) : ""));
			};
			fields += field(g, "medias", list(g, 8, media));
			for (const char* key : { "released_at_WORLD", "released_at_US", "released_at_PAL", "released_at_JPN" })
				if (oneIn(g, 2))
					fields += field(g, key, pick(g, { "null", "\"1994-03-19T00:00:00\"", "\"\"" }));
			return object(fields);
		}

		inline std::string hfsPage(std::mt19937_64& g, const std::string& searched)
		{
			std::string results;
			const std::size_t count = 1 + static_cast<std::size_t>(g() % 3);
			for (std::size_t i = 0; i < count; ++i)
				results += (i == 0 ? "" : ",") + hfsGame(g, searched, i == 0);
			return object(field(g, "count", pick(g, { "3", "3", "0" })) + field(g, "results", "[" + results + "]"));
		}

		inline std::string igdbGames(std::mt19937_64& g, const std::string& searched)
		{
			const auto company = [&g]
			{
				return object(field(g, "company", object(field(g, "name", quoted(pick(g, { "Capcom", "Sega", "Nintendo", "\\u00c9t\\u00e9" }))))) + field(g, "developer", pick(g, { "true", "false" })) + field(g, "publisher", pick(g, { "true", "false" })));
			};
			const auto picture = [&g]
			{
				return object(oneIn(g, 4) ? "" : field(g, "image_id", quoted("co" + std::to_string(g() % 1000))));
			};
			const auto gameOf = [&g, &company, &picture, &searched](bool first)
			{
				std::string fields = field(g, "name", quoted(first && !searched.empty() ? searched : namePool(g))) + field(g, "summary", quoted(pick(g, { "A great game.", "", "Text.\\r\\nMore." }))) + field(g, "involved_companies", list(g, 4, company));
				if (!oneIn(g, 4))
					fields += field(g, "cover", picture()) + field(g, "screenshots", list(g, 3, picture)) + field(g, "artworks", list(g, 3, picture));
				return object(fields);
			};
			std::string body;
			const std::size_t count = 1 + static_cast<std::size_t>(g() % 3);
			for (std::size_t i = 0; i < count; ++i)
				body += (i == 0 ? "" : ",") + gameOf(i == 0);
			return "[" + body + "]";
		}

		inline std::string arcadeDbPage(std::mt19937_64& g, const std::string& searched)
		{
			const auto gameOf = [&g, &searched](bool first)
			{
				std::string fields = field(g, "title", quoted(first && !searched.empty() ? searched : namePool(g))) + field(g, "players", pick(g, { "1", "2", "4", "\"2\"", "null" }));
				for (const char* key : { "short_title", "history", "year", "manufacturer", "genre" })
					if (!oneIn(g, 3))
						fields += field(g, key, quoted(std::string(key) == "year" ? pick(g, { "1991", "1994", "1985" }) : pick(g, { "A famous arcade classic.", "Text.\\r\\nMore.", "", "\\u30ab" })));
				for (const char* key : { "url_image_ingame", "url_image_title", "url_image_flyer", "url_image_marquee", "url_video_shortplay", "url_video_shortplay_hd" })
					if (!oneIn(g, 3))
						fields += field(g, key, oneIn(g, 5) ? "\"\"" : quoted("https://images.arcadeitalia.net/" + std::to_string(g() % 1000) + (g() % 2 ? ".png" : ".mp4")));
				return object(fields);
			};
			std::string body;
			const std::size_t count = 1 + static_cast<std::size_t>(g() % 3);
			for (std::size_t i = 0; i < count; ++i)
				body += (i == 0 ? "" : ",") + gameOf(i == 0);
			return object(field(g, "release", pick(g, { "4", "4", "5", "3" })) + field(g, "result", "[" + body + "]"));
		}

		inline std::string steamStoreSearch(std::mt19937_64& g, const std::string& searched)
		{
			const auto gameOf = [&g, &searched](bool first)
			{
				return object(field(g, "id", std::to_string(1 + g() % 5)) + field(g, "type", quoted(pick(g, { "app", "app", "bundle" }))) + field(g, "name", quoted(first && !searched.empty() ? searched : namePool(g))));
			};
			std::string body;
			const std::size_t count = 1 + static_cast<std::size_t>(g() % 4);
			for (std::size_t i = 0; i < count; ++i)
				body += (i == 0 ? "" : ",") + gameOf(i == 0);
			return object(field(g, "items", "[" + body + "]"));
		}

		inline std::string steamTitle(std::mt19937_64& g)
		{
			std::string title;
			const std::size_t count = static_cast<std::size_t>(g() % 5);
			for (std::size_t i = 0; i < count; ++i)
				title += pick(g, { "Portal", "2", "II", "The", "Game", "Baldur's", "X", "Edition", "Remastered" }) + pick(g, { " ", " ", "", ": ", "-" });
			return title.empty() ? "Portal 2" : title;
		}

		inline std::string steamStoreItem(std::mt19937_64& g, int appId)
		{
			const auto fileOf = [&g]
			{ return quoted(pick(g, { "a.jpg", "ss_1.jpg", "b.png", "c/b.png" })); };
			const std::string basic = field(g, "short_description", quoted(pick(g, { "One.\\r\\nTwo.", "", "A fun game." }))) +
			    field(g, "developers", list(g, 3, [&g]
			                               { return object(field(g, "name", quoted(pick(g, { "Dev A", "Dev B", "Sega" })))); })) +
			    field(g, "publishers", list(g, 2, [&g]
			                               { return object(field(g, "name", quoted(pick(g, { "Pub X", "Pub Y" })))); }));
			const std::string assets = field(g, "asset_url_format", quoted("steam/apps/" + std::to_string(appId) + "/${FILENAME}?t=1")) +
			    field(g, "library_capsule", fileOf()) + field(g, "library_capsule_2x", fileOf()) + field(g, "library_hero", fileOf());
			return object(
			    field(g, "appid", std::to_string(appId)) +
			    field(g, "success", pick(g, { "1", "1", "15" })) +
			    field(g, "type", pick(g, { "0", "0", "11" })) +
			    field(g, "name", quoted(steamTitle(g))) +
			    field(g, "tagids", list(g, 4, [&g]
			                           { return pick(g, { "9", "19", "21", "122", "599", "699", "701", "1625", "1663" }); })) +
			    field(g, "basic_info", object(basic)) +
			    field(g, "release", object(field(g, "is_coming_soon", pick(g, { "false", "false", "true" })) + field(g, "steam_release_date", std::to_string(951782400 + static_cast<std::int64_t>(g() % 1000000000))))) +
			    field(g, "assets", object(assets)) +
			    field(g, "screenshots", object(field(g, "all_ages_screenshots", list(g, 2, [&g]
			                                                                        { return object(field(g, "filename", quoted("ss_" + std::to_string(g() % 100) + ".jpg"))); })))) +
			    field(g, "categories", object(field(g, "supported_player_categoryids", list(g, 3, [&g]
			                                                                               { return pick(g, { "1", "2", "9", "49" }); })))) +
			    field(g, "reviews", object(field(g, "summary_filtered", object(field(g, "review_count", pick(g, { "0", "9", "5000" })) + field(g, "percent_positive", std::to_string(g() % 101)))))) +
			    field(g, "trailers", object(field(g, "highlights", list(g, 2, [&g]
			                                                           { return object(field(g, "microtrailer", list(g, 2, [&g]
				                                                                                                    { return object(field(g, "filename", quoted("micro/" + std::to_string(g() % 100) + ".mp4")) + field(g, "type", quoted(pick(g, { "video/mp4", "video/webm" })))); }))); })))));
		}

		inline std::string steamItems(std::mt19937_64& g, const std::string& question)
		{
			std::string items;
			const std::string key = "\"appid\":";
			for (std::size_t at = question.find(key); at != std::string::npos; at = question.find(key, at + 1))
				items += (items.empty() ? "" : ",") + steamStoreItem(g, std::atoi(question.c_str() + at + key.size()));
			return object(field(g, "response", object(field(g, "store_items", "[" + items + "]"))));
		}

		inline std::string steamGridGame(std::mt19937_64& g)
		{
			return object(field(g, "data", object(field(g, "id", std::to_string(1 + g() % 9)) + field(g, "name", quoted(namePool(g))))));
		}

		inline std::string steamGridSearch(std::mt19937_64& g, const std::string& searched)
		{
			const auto gameOf = [&g, &searched](bool first)
			{
				return object(field(g, "id", std::to_string(1 + g() % 9)) + field(g, "name", quoted(first && !searched.empty() ? searched : namePool(g))));
			};
			std::string body;
			const std::size_t count = 1 + static_cast<std::size_t>(g() % 4);
			for (std::size_t i = 0; i < count; ++i)
				body += (i == 0 ? "" : ",") + gameOf(i == 0);
			return object(field(g, "data", "[" + body + "]"));
		}

		inline std::string steamGridImages(std::mt19937_64& g)
		{
			const auto picture = [&g]
			{
				return object(field(g, "url", quoted(pick(g, { "https://cdn2.steamgriddb.com/grid/a.png", "https://cdn2.steamgriddb.com/grid/b.jpg", "https://cdn3.steamgriddb.com/logo/c.png" }))) + field(g, "width", pick(g, { "600", "1920", "3840" })));
			};
			return object(field(g, "data", list(g, 5, picture)));
		}
	}   // namespace detail

	inline Reply answer(std::uint64_t story, const std::string& host, const std::string& target, const std::string& posted, int times)
	{
		using namespace detail;
		std::mt19937_64 g(makeSeed(story, host, target, posted));

		if (host != "api.screenscraper.fr" && host != "api.thegamesdb.net" && host != "db.hfsplay.fr" &&
		    host != "id.twitch.tv" && host != "api.igdb.com" && host != "adb.arcadeitalia.net" &&
		    host != "store.steampowered.com" && host != "api.steampowered.com" && host != "www.steamgriddb.com")
			return fileReply(g, target, times);

		const std::string searched = searchedText(target, posted);

		if (host == "api.screenscraper.fr")
		{
			if (target.find("ssuserInfos.php") != std::string::npos)
				return lightBody(g, "<Data><ssuser><maxthreads>" + std::to_string(1 + g() % 9) + "</maxthreads></ssuser></Data>", "text/xml");
			return heavyBody(g, screenScraperXml(g, searched), "text/xml", times);
		}

		if (host == "api.thegamesdb.net")
		{
			if (target.find("Games/Images") != std::string::npos)
				return heavyBody(g, gamesDbImages(g, target), "application/json", times);
			if (target.find("/Genres") != std::string::npos)
				return heavyBody(g, gamesDbNames(g, "genres"), "application/json", times);
			if (target.find("/Developers") != std::string::npos)
				return heavyBody(g, gamesDbNames(g, "developers"), "application/json", times);
			if (target.find("/Publishers") != std::string::npos)
				return heavyBody(g, gamesDbNames(g, "publishers"), "application/json", times);
			return heavyBody(g, gamesDbPage(g, searched), "application/json", times);
		}

		if (host == "db.hfsplay.fr")
		{
			if (target.find("/auth/token") != std::string::npos)
				return lightBody(g, object(field(g, "token", quoted("0123abcd"))), "application/json");
			return heavyBody(g, hfsPage(g, searched), "application/json", times);
		}

		if (host == "id.twitch.tv")
			return lightBody(g, object(field(g, "access_token", quoted("0123abcd"))), "application/json");

		if (host == "api.igdb.com")
			return heavyBody(g, igdbGames(g, searched), "application/json", times);

		if (host == "adb.arcadeitalia.net")
			return heavyBody(g, arcadeDbPage(g, searched), "application/json", times);

		if (host == "store.steampowered.com")
			return heavyBody(g, steamStoreSearch(g, searched), "application/json", times);

		if (host == "api.steampowered.com")
			return heavyBody(g, steamItems(g, queryValue(target, "input_json")), "application/json", times);

		if (host == "www.steamgriddb.com")
		{
			if (target.find("search/autocomplete/") != std::string::npos)
				return heavyBody(g, steamGridSearch(g, searched), "application/json", times);
			if (target.find("games/steam/") != std::string::npos)
				return heavyBody(g, steamGridGame(g), "application/json", times);
			return heavyBody(g, steamGridImages(g), "application/json", times);
		}

		return fileReply(g, target, times);
	}
}   // namespace ScraperSites
