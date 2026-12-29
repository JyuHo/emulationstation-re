// Compares how the components share the pictures and the fonts in Rust (es-utils/src/shared.rs) with the C++ code it
// replaced (reference/OldShared.h): what is open, what the graphics card is asked, the sizes and the memory. Built with
// -DES_TESTS=ON, run with ctest.

#include "es_rust_fonts.h"
#include "es_rust_textures.h"
#include "reference/OldShared.h"
#include "utils/RustText.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <random>
#include <thread>
#include <unistd.h>
#include <vector>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	std::mt19937 generator(20261228);   // always the same data, so a failure can be reproduced
	int failures = 0;
	size_t lines = 0;

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void fail(const std::string& why)
	{
		if (++failures <= 10)
			printf("FAILED %s\n", why.c_str());
	}

	// What the thread that draws asks, from one side
	struct Card
	{
		std::vector<std::string> log;
		uint32_t next = 0;

		uint32_t create(int width, int height)
		{
			log.push_back("create " + std::to_string(++next) + " " + std::to_string(width) + "x" + std::to_string(height));
			return next;
		}
		void add(const std::string& what, uint32_t id) { log.push_back(what + " " + std::to_string(id)); }
	};
	Card cards[2];
	Card* card = cards;   // the one of the side that is called

	template<typename Act>
	auto on(int side, Act act)
	{
		card = &cards[side];
		return act();
	}

	void compareLogs(const std::string& what)
	{
		if (cards[0].log != cards[1].log)
		{
			const auto [old, now] = std::mismatch(cards[0].log.begin(), cards[0].log.end(), cards[1].log.begin(), cards[1].log.end());
			fail(what + "\n  old: " + (old == cards[0].log.end() ? "nothing" : *old) + "\n  new: " + (now == cards[1].log.end() ? "nothing" : *now));
		}
		lines += cards[0].log.size();
		cards[0].log.clear();
		cards[1].log.clear();
	}

	void nothing(void*, EsAppend) noexcept {}

	void same(EsText path, void* out, EsAppend append) noexcept
	{
		append(out, path.data, path.length);
	}

	std::string home;

	// In the folder of the test instead of those of ES
	void resourcePath(EsText path, void* out, EsAppend append) noexcept
	{
		same(view(home + text(path).substr(1)), out, append);
	}

	// A picture of 64 x 64, or smaller in its limit
	void decode(EsText, int32_t, EsPictureLimit limit, EsReadPicture* out) noexcept
	{
		const float asked = std::min(limit.width, limit.height);
		const int32_t side = asked >= 1.0f && asked < 64.0f ? static_cast<int32_t>(asked) : 64;
		out->own = { 64, 64 };
		out->size = { side, side };
		out->pixels = new uint8_t[static_cast<size_t>(out->size.width) * out->size.height * 4]();
	}

	EsTextures* openTextures()
	{
		static const EsTextureFunctions FUNCTIONS = {
			[](const EsNewTexture* texture, const uint8_t*) { return card->create(texture->size.width, texture->size.height); },
			[](uint32_t id, EsPixels, const uint8_t*) { card->add("update", id); },
			[](uint32_t id) { card->add("bind", id); },
			[](uint32_t id) { card->add("destroy", id); },
			decode,
			[](uint8_t* pixels) { delete[] pixels; },
			[](char*, void*, EsChooseDrawing) { return false; },
			[]() { return false; },
			[](EsText, int32_t, int32_t, void*, EsAppend) {},
			[](EsText, EsText) { return false; },
			[]() { return EsPixels{ 640, 480 }; },
			[]() { return true; },
			[]() { return true; },
			[]() { return static_cast<size_t>(1) << 30; },
			nothing,
			nothing,
			resourcePath,
			[](EsTextureLevel, EsText) {},
		};
		return es_textures_open(&FUNCTIONS);
	}

	bool drawLetter(void*, uint32_t, EsFontLetter* out) noexcept
	{
		static const uint8_t PIXELS[64] = {};
		*out = { 8, 8, { 0, 8 }, 9, PIXELS, 8, false };
		return true;
	}

	const EsFonts* openFonts()
	{
		static const EsFontFunctions FUNCTIONS = {
			[](const uint8_t*, size_t, int32_t size) -> void*
			{ card->add("open", size); return new int32_t(size); },
			[](void* face) { card->add("close", *static_cast<int32_t*>(face)); delete static_cast<int32_t*>(face); },
			[](void*, uint32_t letter) { return letter; },
			drawLetter,
			[](void*, uint32_t, uint32_t) { return 0.0f; },
			nullptr,
			[](EsText, void*, EsAppend) { return false; },
			same,
			[](EsText) { return true; },
			[](void*, EsAppend) {},
			[](EsText, float (*)[2]) -> void* { return nullptr; },
			[](void*) {},
			[]() { return 640; },
			[]() { return false; },
			[](EsText line) { card->log.push_back(text(line)); },
			[](int32_t side) { return card->create(side, side); },
			[](uint32_t id, const int32_t (*)[4], const uint8_t*) { card->add("update", id); },
			[](uint32_t id) { card->add("destroy", id); },
			[](uint32_t id) { card->add("bind", id); },
			[](const float (*)[16]) {},
			[](EsVertex*, size_t, const EsFontLook*, bool) {},
			[](void*, EsVertex (*)[4]) {},
		};
		return es_fonts_open(&FUNCTIONS);
	}

	struct OldTexture : OldShared::IReloadable
	{
		explicit OldTexture(EsTexture* opened) :
		    texture(opened) {}
		OldTexture(const OldTexture&) = delete;
		OldTexture& operator=(const OldTexture&) = delete;
		~OldTexture() override { es_texture_close(texture); }
		bool unload() override { return es_texture_unload(texture); }
		void reload() override { es_texture_ask(texture); }
		void showIn(const EsPictureLimit& limit) const { es_texture_show_in(texture, limit); }

		EsTexture* const texture;
	};

	struct OldFont : OldShared::IReloadable
	{
		explicit OldFont(EsFont* opened) :
		    font(opened) {}
		OldFont(const OldFont&) = delete;
		OldFont& operator=(const OldFont&) = delete;
		~OldFont() override { es_font_close(font); }
		bool unload() override { return es_font_unload(font); }
		void reload() override { es_font_reload(font); }

		EsFont* const font;
	};

	template<typename Old, typename New>
	struct Pair
	{
		std::shared_ptr<Old> old;
		New* now;
	};

	// Which ones are the same object, for each of them the first one
	template<typename List, typename Same>
	std::vector<size_t> groups(const List& list, Same isSame)
	{
		std::vector<size_t> out;
		for (const auto& item : list)
			out.push_back(std::find_if(list.begin(), list.end(), [&](const auto& other)
			                  { return isSame(item, other); }) -
			    list.begin());
		return out;
	}

	class Textures
	{
	public:
		~Textures()
		{
			while (!mPairs.empty())
				close(0);
			for (int side = 0; side < 2; ++side)
				on(side, [&]
				    { es_textures_close(mStores[side]); });
			compareLogs("the end of the pictures");
		}

		void step()
		{
			const int what = mPairs.empty() ? 0 : below(16);
			std::string done = std::to_string(what);
			const size_t index = mPairs.empty() ? 0 : below(static_cast<int>(mPairs.size()));
			if (what <= 4)
				done += open();
			else if (what <= 7)
				close(index);
			else if (what == 8)
			{
				on(0, [&]
				    { mManager.unloadAll(); });
				on(1, [&]
				    { es_textures_unload_all(mStores[1]); });
			}
			else if (what == 9)
			{
				on(0, [&]
				    { mManager.reloadAll(); });
				on(1, [&]
				    { es_textures_reload_all(mStores[1]); });
			}
			else if (what == 10)
			{
				mManager.removeReloadable(mPairs[index].old);
				es_textures_keep_once(mStores[1], mPairs[index].now);
			}
			else if (what == 11)
			{
				std::erase_if(mKnown, [](const auto& item)
				    { return item.second.expired(); });
				es_textures_forget_closed(mStores[1]);
			}
			else if (what == 12)
				replace(index);
			else
				bind(index);
			compare(done);
		}

	private:
		std::string open()
		{
			const std::string paths[] = { "", home + "/a.png", home + "/b.png", ":/c.png" };
			const std::string path = paths[below(4)];
			const std::string group = below(3) == 0 ? "grid" : "";
			const EsTextureOptions options = { below(4) == 0, below(4) > 0, below(2) == 0, false };
			const EsPictureLimit limit = { static_cast<float>(below(80)), static_cast<float>(below(80)), false };
			const EsPictureLimit* max = below(2) == 0 ? &limit : nullptr;
			const bool isShared = below(4) > 0;

			Pair<OldTexture, EsTexture> pair;
			pair.old = on(0, [&]
			    { return OldShared::getTexture<OldTexture>(mManager, mKnown, path, options.isRepeated, options.isSmooth, isShared, max, group, [&]
				      { return std::make_shared<OldTexture>(es_texture_open(mStores[0], view(path), options, path.empty() ? nullptr : max)); }); });
			pair.now = on(1, [&]
			    { return es_texture_share(mStores[1], view(path), view(group), options, max, isShared); });
			mPairs.push_back(std::move(pair));
			return " open " + path + (isShared ? " shared" : "");
		}

		void close(size_t index)
		{
			on(0, [&]
			    { mPairs[index].old.reset(); });
			on(1, [&]
			    { es_texture_close(mPairs[index].now); });
			mPairs.erase(mPairs.begin() + static_cast<std::ptrdiff_t>(index));
		}

		// Only changes those that stay in memory
		void replace(size_t index)
		{
			on(0, [&]
			    { es_texture_replace(mPairs[index].old->texture, view("a file")); });
			on(1, [&]
			    { es_texture_replace(mPairs[index].now, view("a file")); });
		}

		void bind(size_t index)
		{
			// A thread could read it before the end of the call, on one side only
			pause(true);
			const bool old = on(0, [&]
			    { return es_texture_bind(mPairs[index].old->texture); });
			const bool now = on(1, [&]
			    { return es_texture_bind(mPairs[index].now); });
			pause(false);
			if (old != now)
				fail("bind");
		}

		void pause(bool isPaused) const
		{
			es_textures_pause(mStores[0], isPaused);
			es_textures_pause(mStores[1], isPaused);
		}

		void settle() const
		{
			while (es_textures_queue_length(mStores[0]) + es_textures_queue_length(mStores[1]) > 0)
				std::this_thread::sleep_for(std::chrono::microseconds(20));
		}

		void compare(const std::string& what) const
		{
			settle();
			compareLogs("pictures: " + what);
			for (const auto& [old, now] : mPairs)
			{
				const EsPixels before = es_texture_size(old->texture);
				const EsPixels after = es_texture_size(now);
				if (before.width != after.width || before.height != after.height || es_texture_is_loaded(old->texture) != es_texture_is_loaded(now))
					fail("a picture after " + what);
				if (es_texture_is_shared(now) != (old.use_count() > 1))
					fail("who shows a picture after " + what);
			}
			// It would be twice there if a picture was open twice
			for (uint8_t type = 0; type < 4; ++type)
				if (es_textures_memory(mStores[0], type) != es_textures_memory(mStores[1], type))
					fail("the memory after " + what);
		}

		EsTextures* const mStores[2] = { openTextures(), openTextures() };
		OldShared::ResourceManager mManager;
		std::map<std::tuple<std::string, bool, bool, std::string>, std::weak_ptr<OldTexture>> mKnown;
		std::vector<Pair<OldTexture, EsTexture>> mPairs;
	};

	class Fonts
	{
	public:
		~Fonts()
		{
			while (!mPairs.empty())
				close(0);
			compareLogs("the end of the fonts");
		}

		void step()
		{
			const int what = mPairs.empty() ? 0 : below(12);
			const size_t index = mPairs.empty() ? 0 : below(static_cast<int>(mPairs.size()));
			if (what <= 3)
				open();
			else if (what <= 6)
				close(index);
			else if (what == 7)
			{
				on(0, [&]
				    { mManager.unloadAll(); });
				on(1, [&]
				    { es_fonts_unload_all(mFonts[1]); });
			}
			else if (what == 8)
			{
				on(0, [&]
				    { mManager.reloadAll(); });
				on(1, [&]
				    { es_fonts_reload_all(mFonts[1]); });
			}
			else if (what == 9)
			{
				mManager.removeReloadable(mPairs[index].old);
				es_fonts_keep_once(mFonts[1], mPairs[index].now);
			}
			else
				write(index);
			compare("fonts: " + std::to_string(what));
		}

	private:
		void open()
		{
			const std::string path = below(2) == 0 ? ":/a.ttf" : "/b.ttf";
			const int size = below(3);
			const int drawn = size == 0 ? 2 : size * 10;
			Pair<OldFont, EsFont> pair;
			pair.old = on(0, [&]
			    { return OldShared::getFont<OldFont>(mManager, mKnown, path, size, [&]
				      { return std::make_shared<OldFont>(es_font_open(mFonts[0], view(path), drawn)); }); });
			pair.now = on(1, [&]
			    { return es_font_share(mFonts[1], view(path), size, drawn); });
			mPairs.push_back(std::move(pair));
		}

		void close(size_t index)
		{
			on(0, [&]
			    { mPairs[index].old.reset(); });
			on(1, [&]
			    { es_font_close(mPairs[index].now); });
			mPairs.erase(mPairs.begin() + static_cast<std::ptrdiff_t>(index));
		}

		void write(size_t index)
		{
			const std::string words(1, static_cast<char>('a' + below(26)));
			const EsTextSize old = on(0, [&]
			    { return es_font_text_size(mPairs[index].old->font, view(words), 1.5f, 0.0f); });
			const EsTextSize now = on(1, [&]
			    { return es_font_text_size(mPairs[index].now, view(words), 1.5f, 0.0f); });
			if (old.width != now.width || old.height != now.height)
				fail("the size of a text");
		}

		void compare(const std::string& what) const
		{
			compareLogs(what);
			const auto old = groups(mPairs, [](const auto& a, const auto& b)
			    { return a.old == b.old; });
			const auto now = groups(mPairs, [](const auto& a, const auto& b)
			    { return es_font_is_same(a.now, b.now); });
			if (old != now)
				fail("the shared fonts after " + what);

			size_t memory = 0;
			for (const auto& [key, font] : mKnown)
				if (const auto open = font.lock())
					memory += es_font_memory(open->font);
			if (memory != es_fonts_memory(mFonts[1]))
				fail("the memory after " + what);
		}

		static inline const EsFonts* const mFonts[2] = { openFonts(), openFonts() };
		OldShared::ResourceManager mManager;
		std::map<std::pair<std::string, int>, std::weak_ptr<OldFont>> mKnown;
		std::vector<Pair<OldFont, EsFont>> mPairs;
	};

	template<typename Kind>
	void run(int rounds)
	{
		for (int i = 0; i < rounds && failures == 0; ++i)
		{
			Kind kind;
			for (int j = 0; j < 100 && failures == 0; ++j)
				kind.step();
		}
	}
}   // namespace

int main()
{
	const char* folder = getenv("TMPDIR");
	home = std::string(folder != nullptr ? folder : "/tmp") + "/es-shared-" + std::to_string(getpid());
	std::filesystem::create_directories(home);
	for (const char* name : { "/a.png", "/b.png", "/c.png" })
		std::ofstream(home + name) << "a file";
	run<Textures>(400);
	run<Fonts>(400);
	std::filesystem::remove_all(home);
	if (failures > 0)
	{
		printf("%d failures\n", failures);
		return 1;
	}
	printf("OK: the same as the C++ code, %zu lines\n", lines);
	return 0;
}
