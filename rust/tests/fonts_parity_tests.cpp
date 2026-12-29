// Compares the fonts in Rust with the C++ code they replaced (reference/OldFont.h): the same fonts of ES, texts and
// drawings, on a card that writes what it is asked. FreeType, HarfBuzz and FriBidi are the real ones.
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldFont.h"
#include "resources/FontLibrary.h"
#include "utils/RustText.h"

#include <cstdio>
#include <cstdlib>
#include <random>

namespace
{
	using FontWorld::settings;
	using Utils::RustText::text;
	using Utils::RustText::view;

	std::mt19937 generator;
	size_t lines = 0;

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool isOnce(int times)
	{
		return below(times) == 0;
	}

	template <typename T, size_t N>
	const T& oneOf(const T (&items)[N])
	{
		return items[below(N)];
	}

	// What the new fonts ask
	EsFontFunctions functions()
	{
		EsFontFunctions out = {};
		FontLibrary::addTo(out);
		out.fromRight = [](EsText line, void* to, EsAppend append)
		{
			if (!settings.isFromRight)
				return false;
			const std::string ordered = FontLibrary::orderFromRight(text(line));
			append(to, view(ordered).data, ordered.size());
			return true;
		};
		out.read = [](EsText path, void* to, EsAppend append)
		{
			const std::string file = FontWorld::file(text(path));
			append(to, view(file).data, file.size());
		};
		out.hasFile = [](EsText path)
		{ return FontWorld::hasFile(text(path)); };
		out.folders = [](void* to, EsAppend add)
		{
			for (const std::string& folder : FontWorld::folders())
				add(to, view(folder).data, folder.size());
		};
		out.picture = [](EsText path, float (*size)[2]) -> void*
		{
			if (!FontWorld::isPicture(text(path)))
				return nullptr;
			const auto [width, height] = FontWorld::pictureSize(text(path));
			(*size)[0] = width;
			(*size)[1] = height;
			return new std::string(text(path));
		};
		out.freePicture = [](void* picture)
		{ delete static_cast<std::string*>(picture); };
		out.screenWidth = []
		{ return static_cast<int32_t>(settings.screenWidth); };
		out.isBetweenPixels = []
		{ return settings.isBetweenPixels; };
		out.error = [](EsText) {};
		out.create = [](int32_t side)
		{ return FontWorld::card->create(side); };
		out.update = [](uint32_t id, const int32_t (*place)[4], const uint8_t* pixels)
		{ FontWorld::card->update(id, (*place)[0], (*place)[1], (*place)[2], (*place)[3], pixels); };
		out.destroy = [](uint32_t id)
		{ FontWorld::card->destroy(id); };
		out.bind = [](uint32_t id)
		{ FontWorld::card->bind(id); };
		out.setMatrix = [](const float (*matrix)[16])
		{ FontWorld::card->setMatrix(*matrix); };
		out.draw = [](EsVertex* letters, size_t count, const EsFontLook* look, bool isChanged)
		{
			std::string shader;
			if (look->outline >= 0)
				shader = ":/shaders/text-outline.glsl " + std::to_string(look->outline) + " " + Utils::String::toHexString(look->outlineColor);
			else if (look->shader != nullptr)
				shader = static_cast<const char*>(look->shader);
			FontWorld::card->draw({ letters, letters + count }, shader, isChanged);
		};
		out.drawPicture = [](void* picture, EsVertex(*corners)[4])
		{
			const std::string& path = *static_cast<std::string*>(picture);
			FontWorld::card->journal.push_back("picture " + path);
			if (FontWorld::isRead(path))
				FontWorld::card->draw({ *corners, *corners + 4 }, "", true);
		};
		return out;
	}

	std::string words()
	{
		static const char* PARTS[] = { "a", "B", "word", "AVATo", "Ty", " ", " ", " ", "\n", "\n", "\t", "\t", "\r", "(USA)", "(", ")", "[", "]", "[b1]", "12", ".", "é", "çŒ", "Жук", "אב", "שלום", "א", "العربية", "سلام", "م", "日本", "中", "한국", "ㅏ", "😀", "\xEF\x80\x81", "\xEF\x83\xBF", "\xEF\x8C\x80", "\xEF\x8C\x85", "\xEF\x8C\x87", "\xEF\x8C\x8A", "\xEF\x90\x80", "\xEF\x90\x81", "\xEF\x90\x82", "\xC3", "\xE6\x97", "\xFF", "averyveryverylongword" };
		std::string result;
		const bool isArabic = isOnce(4);
		for (int i = below(isOnce(5) ? 60 : 12); i > 0; --i)
			result += isArabic ? oneOf({ "العربية", "سلام", "م", " ", "\n", "لا", "،" }) : oneOf(PARTS);
		if (isOnce(40) && !settings.isFromRight)   // the old code cut the text there before it put it in order
			result += '\0';
		if (isOnce(6))
			result += "A";
		return result;
	}

	// Whether each letter has all its bytes
	bool isWhole(const std::string& text)
	{
		for (size_t i = 0; i < text.size();)
		{
			const auto first = static_cast<unsigned char>(text[i++]);
			for (int more = first < 0x80 ? 0 : first >= 0xF8 ? 9 : first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : 1; more > 0; --more)
				if (i >= text.size() || (static_cast<unsigned char>(text[i++]) & 0xC0) != 0x80)
					return false;
		}
		return true;
	}

	struct Written
	{
		std::unique_ptr<OldFont::TextCache> old;
		EsDrawnText* now;
		OldFont::Renderer::ShaderInfo shader;
	};
	struct Pair
	{
		std::shared_ptr<OldFont::Font> old;
		EsFont* now;
		std::vector<Written> texts;
	};

	std::string escaped(const std::string& text)
	{
		std::string out;
		for (const char c : text)
			out += c == '\n' ? "\\n" : c == '\r' ? "\\r" : c == '\t' ? "\\t" : c == '\0' ? "\\0" : std::string(1, c);
		return out;
	}

	struct Test
	{
		unsigned int seed;
		EsFonts* fonts;
		FontWorld::Card cards[2];
		std::vector<Pair> pairs;
		std::vector<std::string> steps;

		[[noreturn]] void fail(const std::string& old, const std::string& now)
		{
			printf("FAILED, seed %u\n", seed);
			for (size_t i = steps.size() - std::min<size_t>(steps.size(), 12); i < steps.size(); ++i)
				printf("  %s\n", escaped(steps[i]).c_str());
			printf("old: %s\nnew: %s\n", escaped(old).c_str(), escaped(now).c_str());
			exit(1);
		}

		template <typename Old, typename New>
		void both(const std::string& what, Old&& old, New&& now)
		{
			steps.push_back(what);
			std::string answers[2];
			FontWorld::card = &cards[0];
			answers[0] = old();
			FontWorld::card = &cards[1];
			answers[1] = now();
			if (answers[0] != answers[1])
				fail(answers[0], answers[1]);
			compare();
		}

		void compare()
		{
			auto& [old, now] = cards;
			if (old.isReloading)   // the letters are not drawn again in the same order
			{
				std::sort(old.journal.begin(), old.journal.end());
				std::sort(now.journal.begin(), now.journal.end());
			}
			for (size_t i = 0; i < std::max(old.journal.size(), now.journal.size()); ++i)
			{
				const std::string before = i < old.journal.size() ? old.journal[i] : "nothing";
				const std::string after = i < now.journal.size() ? now.journal[i] : "nothing";
				if (before != after)
					fail(before, after);
			}
			lines += old.journal.size() + 1;
			old.journal.clear();
			now.journal.clear();
		}

		void open();
		void measure(Pair& pair);
		void write(Pair& pair);
		void draw(Pair& pair);
		void change(Pair& pair);
		void close(size_t index);
		void run(int count);
	};

	std::string shown(float width, float height)
	{
		char out[64];
		snprintf(out, sizeof out, "%a %a", width, height);
		return out;
	}

	std::string shown(const EsTextSize& size)
	{
		return shown(size.width, size.height);
	}

	std::string shown(const Vector2f& size)
	{
		return shown(size.x(), size.y());
	}

	void Test::open()
	{
		static const char* PATHS[] = { ":/ubuntu_condensed.ttf", ":/ubuntu_condensed.ttf", ":/ChakraPetch-Bold.ttf", ":/Vazirmatn-Regular.ttf", ":/Rubik-Regular.ttf", ":/PyeojinGothic-Medium.ttf", ":/DroidSansFallbackFull.ttf", ":/fontawesome-webfont.ttf", ":/nothing.ttf", ":/splash.svg" };
		const std::string path = oneOf(PATHS);
		const int size = isOnce(8) ? below(300) + 1 : below(60) + 2;
		Pair pair = {};
		both(
		    "open " + path + " " + std::to_string(size), [&]
		    { pair.old = std::make_shared<OldFont::Font>(size, path); return shown(pair.old->getHeight(1.5f), pair.old->getHeight(1.0f)); },
		    [&]
		    { pair.now = es_font_open(fonts, view(path), size); return shown(es_font_line(pair.now, 1.5f), es_font_line(pair.now, 1.0f)); });
		pairs.push_back(std::move(pair));
	}

	void Test::measure(Pair& pair)
	{
		const std::string words = ::words();
		const float line = oneOf({ 1.5f, 1.0f, 1.2f });
		const float letters = isOnce(3) ? static_cast<float>(below(40) - 10) / 8.0f : 0.0f;
		const float width = static_cast<float>(below(4000)) / 3.0f;
		const size_t cursor = below(static_cast<int>(words.size()) + 1);

		both(
		    "size " + words, [&]
		    { return shown(pair.old->sizeText(words, line, letters)); },
		    [&]
		    { return shown(es_font_text_size(pair.now, view(words), line, letters)); });
		both(
		    "wrap " + std::to_string(width) + " " + words, [&]
		    { return pair.old->wrapText(words, width, letters); },
		    [&]
		    {
			    std::string out;
			    es_font_wrap(pair.now, view(words), width, letters, &out, Utils::RustText::append);
			    return out;
		    });
		if (width > 100.0f && isWhole(words))   // the old code went back to another place in a letter that was cut
			both(
			    "cursor " + std::to_string(cursor) + " " + words, [&]
			    { return shown(pair.old->getWrappedTextCursorOffset(words, width, ::Utils::String::moveCursor(words, 0, static_cast<int>(cursor)), line, letters)); },
			    [&]
			    { return shown(es_font_cursor_place(pair.now, view(words), ::Utils::String::moveCursor(words, 0, static_cast<int>(cursor)), width, line, letters)); });
		both(
		    "letter", [&]
		    { const float height = pair.old->getLetterHeight(); return shown(height, static_cast<float>(pair.old->getMemoryUsage())); },
		    [&]
		    { const float height = es_font_letter_height(pair.now); return shown(height, static_cast<float>(es_font_memory(pair.now))); });
		if (words.find('\0') == std::string::npos)
			both(
			    "order " + words, [&]
		    { return OldFont::Font::processRTLText(words); },
		    [&]
		    { return FontLibrary::orderFromRight(words); });
	}

	void Test::write(Pair& pair)
	{
		const std::string words = ::words();
		const EsTextStyle style = { { static_cast<float>(below(2000) - 500) / 7.0f, static_cast<float>(below(2000) - 500) / 7.0f }, isOnce(3) ? 0.0f : static_cast<float>(below(5000)) / 9.0f, oneOf({ 1.5f, 1.0f, 1.2f }), isOnce(3) ? static_cast<float>(below(40) - 10) / 8.0f : 0.0f, static_cast<uint32_t>(generator()), static_cast<uint8_t>(below(5)) };
		Written written = {};
		if (isOnce(4))
			written.shader.path = "shader of the theme";
		both(
		    "write " + words + ", alignment " + std::to_string(style.alignment), [&]
		    {
			    written.old.reset(pair.old->buildTextCache(words, Vector2f(style.place[0], style.place[1]), style.color, style.width, static_cast<OldFont::Alignment>(style.alignment), style.line, style.letters));
			    written.old->setCustomShader(&written.shader);
			    return shown(written.old->metrics.size); },
		    [&]
		    {
			    written.now = es_font_write(pair.now, view(words), &style);
			    return shown(es_drawn_text_size(written.now)); });
		pair.texts.push_back(std::move(written));
	}

	void Test::draw(Pair& pair)
	{
		if (pair.texts.empty())
			return;
		Written& text = pair.texts[below(static_cast<int>(pair.texts.size()))];
		const char* shader = text.shader.path.empty() ? nullptr : text.shader.path.c_str();
		const uint32_t color = generator();
		const uint32_t other = generator();
		const bool isChanged = !isOnce(3);

		if (isOnce(3))
			both(
			    "color", [&]
			    { isChanged ? text.old->setColor(color) : text.old->setColors(color, other); return ""; },
			    [&]
			    { es_drawn_text_set_color(text.now, color, isChanged ? nullptr : &other); return ""; });
		both(
		    "draw", [&]
		    { pair.old->renderTextCache(text.old.get(), isChanged); return ""; },
		    [&]
		    { es_drawn_text_draw(text.now, shader, isChanged); return ""; });
		both(
		    "draw a gradient", [&]
		    { pair.old->renderGradientTextCache(text.old.get(), color, other); return ""; },
		    [&]
		    { es_drawn_text_draw_gradient(text.now, color, other); return ""; });

		Transform4x4f matrix = Transform4x4f::Identity();
		matrix.translate(static_cast<float>(below(3000)) / 7.0f, static_cast<float>(below(3000)) / 7.0f);
		EsTextGlow glow = { static_cast<uint32_t>(below(10)), isOnce(4) ? other & 0xFFFFFF00u : other, { 0.0f, 0.0f }, static_cast<uint8_t>(below(256)) };
		if (isOnce(2))
			glow.offset[0] = static_cast<float>(below(40)) / 3.0f;
		Vector2f offset(glow.offset[0], glow.offset[1]);
		both(
		    "draw at a place", [&]
		    { pair.old->renderTextCacheEx(text.old.get(), matrix, glow.size, glow.color, offset, glow.opacity); return ""; },
		    [&]
		    { es_drawn_text_draw_at(text.now, reinterpret_cast<const float(*)[16]>(&matrix), &glow, shader); return ""; });
	}

	void Test::change(Pair& pair)
	{
		const auto shownBool = [](bool value)
		{ return std::string(value ? "yes" : "no"); };
		settings.isBetweenPixels = isOnce(3);
		settings.isFromRight = isOnce(3);
		settings.screenWidth = oneOf({ 640, 1280, 1920, 3840 });
		settings.isFull = isOnce(6);
		if (isOnce(2))
			both(
			    "find the pictures", []
			    { OldFont::Font::OnThemeChanged(); return ""; },
			    [&]
			    { es_fonts_find_pictures(fonts); return ""; });
		both(
		    "unload", [&]
		    { const bool was = pair.old->unload(); return shownBool(was) + shownBool(pair.old->unload()); },
		    [&]
		    { const bool was = es_font_unload(pair.now); return shownBool(was) + shownBool(es_font_unload(pair.now)); });
		if (isOnce(2))
			draw(pair);
		cards[0].isReloading = cards[1].isReloading = true;
		both(
		    "reload", [&]
		    { pair.old->reload(); return std::to_string(pair.old->getMemoryUsage()); },
		    [&]
		    { es_font_reload(pair.now); return std::to_string(es_font_memory(pair.now)); });
		cards[0].isReloading = cards[1].isReloading = false;
	}

	void Test::close(size_t index)
	{
		for (const Written& text : pairs[index].texts)
			es_drawn_text_close(text.now);
		pairs[index].texts.clear();
		both(
		    "close", [&]
		    { pairs[index].old.reset(); return ""; },
		    [&]
		    { es_font_close(pairs[index].now); return ""; });
		pairs.erase(pairs.begin() + static_cast<long>(index));
	}

	void Test::run(int count)
	{
		both(
		    "find the pictures", []
		    { OldFont::Font::OnThemeChanged(); return ""; },
		    [&]
		    { es_fonts_find_pictures(fonts); return ""; });
		for (int i = 0; i < count; ++i)
		{
			if (pairs.empty() || (pairs.size() < 4 && isOnce(12)))
				open();
			Pair& pair = pairs[below(static_cast<int>(pairs.size()))];
			switch (below(8))
			{
				case 0:
				case 1:
					measure(pair);
					break;
				case 2:
				case 3:
				case 4:
					write(pair);
					break;
				case 5:
				case 6:
					draw(pair);
					break;
				default:
					change(pair);
			}
			if (isOnce(25))
				close(below(static_cast<int>(pairs.size())));
		}
		while (!pairs.empty())
			close(0);
	}

	void writeFile(const std::string& path)
	{
		std::filesystem::create_directories(std::filesystem::path(path).parent_path());
		std::ofstream(path) << "picture";
	}
}   // namespace

int main(int argc, char** argv)
{
	settings.folder = (std::filesystem::temp_directory_path() / ("es-fonts-" + std::to_string(std::random_device()()))).string();
	for (const char* name : { "first/fontoverrides/F301.png", "first/fontoverrides/.F302.png", "second/fontoverrides/F301.png", "second/fontoverrides/f400.PNG", "second/fontoverrides/0F41.png", "second/fontoverrides/F401.txt", "second/fontoverrides/F402.png/file", "second/fontoverrides/F403.png" })
		writeFile(settings.folder + "/" + name);

	// Those that do not have every font of ES: a few, as they are never closed
	static const std::set<std::string> MISSING[] = { {}, { ":/Vazirmatn-Regular.ttf", ":/flags/ca.png" }, { ":/DroidSansFallbackFull.ttf" } };
	const EsFontFunctions asked = functions();
	EsFonts* fonts[std::size(MISSING)];
	for (EsFonts*& one : fonts)
		one = es_fonts_open(&asked);

	if (OldFont::Font::sLibrary == nullptr)
		OldFont::Font::initLibrary();

	const unsigned int seeds = argc > 1 ? atoi(argv[1]) : 15;
	for (unsigned int seed = 0; seed < seeds; ++seed)
	{
		generator.seed(seed);
		const int kind = below(std::size(MISSING));
		settings.missing = MISSING[kind];
		settings.isFull = settings.isFromRight = settings.isBetweenPixels = false;
		Test{ seed, fonts[kind], {}, {}, {} }.run(60);
	}

	std::filesystem::remove_all(settings.folder);
	printf("OK: the same as the C++ code, %zu lines\n", lines);
	return 0;
}
