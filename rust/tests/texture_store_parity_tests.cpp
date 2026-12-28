// Compares the pictures on the screen in Rust (es-utils/src/texture_store) with the C++ code they replaced (reference/):
// what the graphics card is asked, what the threads read, the sizes and the memory. Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldStore.h"

#include <iterator>
#include <random>
#include <unistd.h>

// The real reading of the drawings (SVG), and the link with the one of the pictures
#define ES_CORE_LOG_H
#undef DPI
#include "../../es-core/src/resources/TextureDrawing.cpp"
#include "../../es-core/src/resources/TextureRead.cpp"

const MaxSizeInfo MaxSizeInfo::Empty;

unsigned char* ImageIO::loadFromMemoryRGBA32(const unsigned char* data, const size_t size, size_t& width, size_t& height, MaxSizeInfo* maxSize, Vector2i* baseSize, Vector2i*, int index)
{
	return TextureWorld::decode(TextureWorld::newReads, data, size, width, height, maxSize, baseSize, index);
}

namespace
{
	using namespace TextureWorld;
	using ::Utils::RustText::text;
	using ::Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20261228);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void give(void* out, EsAppend append, const std::string& value)
	{
		append(out, view(value).data, value.size());
	}

	EsTextures* openStore()
	{
		static const EsTextureFunctions FUNCTIONS = {
			[](const EsNewTexture* texture, const uint8_t* pixels) { return newCard.create(*texture, pixels); },
			[](uint32_t id, EsPixels size, const uint8_t* pixels) { newCard.update(id, size, pixels); },
			[](uint32_t id) { newCard.bind(id); },
			[](uint32_t id) { newCard.destroy(id); },
			TextureHost::decode,
			TextureHost::free,
			TextureHost::draw,
			[]() { return OldStore::TextureData::PdfHandler != nullptr; },
			[](EsText document, int32_t page, int32_t dpi, void* out, EsAppend append) { give(out, append, documentPage(newReads, text(document), page, dpi)); },
			[](EsText video, EsText to) { return saveVideoPicture(newReads, text(video), text(to)); },
			[]() { return world.screen; },
			[]() { return world.savesMemory; },
			[]() { return true; },
			[]() { return (size_t)world.maxMemory * 1024 * 1024; },
			[](void* out, EsAppend append) { give(out, append, home); },
			[](void* out, EsAppend append) { give(out, append, home + "/new"); },
			[](EsText path, void* out, EsAppend append) { give(out, append, resourcePath(text(path))); },
			[](EsTextureLevel, EsText) {},
		};
		return es_textures_open(&FUNCTIONS);
	}

	struct OldDocuments : OldStore::IPdfHandler
	{
		std::string extractPdfPage(const std::string& file, int page, int dpi) override { return documentPage(oldReads, file, page, dpi); }
	};

	void write(const std::string& path, const std::string& content)
	{
		std::ofstream(path, std::ios::binary) << content;
	}

	// An archive whose files are not compressed
	void writeArchive(const std::string& path, const Archive& files)
	{
		const auto number = [](size_t value, int bytes)
		{
			std::string out;
			for (int i = 0; i < bytes; ++i)
				out += static_cast<char>(value >> (8 * i));
			return out;
		};
		std::string out, directory;
		for (const auto& [name, content] : files)
		{
			const std::string sizes = number(es_crc32(0, view(content)), 4) + number(content.size(), 4) + number(content.size(), 4) + number(name.size(), 2) + number(0, 2);
			directory += "PK\1\2" + number(20, 2) + number(20, 2) + number(0, 8) + sizes + number(0, 10) + number(out.size(), 4) + name;
			out += "PK\3\4" + number(20, 2) + number(0, 8) + sizes + name + content;
		}
		const std::string end = "PK\5\6" + number(0, 4) + number(files.size(), 2) + number(files.size(), 2) + number(directory.size(), 4) + number(out.size(), 4) + number(0, 2);
		write(path, out + directory + end);
		archives[path] = files;
	}

	std::vector<std::string> paths;

	void writeFiles()
	{
		namespace fs = std::filesystem;
		fs::create_directories(home + "/resources");
		fs::create_directories(home + "/roms/snes");
		const auto add = [](const std::string& name, const std::string& content)
		{
			write(home + name, content);
			paths.push_back(home + name);
		};
		add("/small.png", "P 40 30");
		add("/medium.jpg", "P 300 200");
		add("/large.webp", "P 900 500");
		add("/high.png", "P 200 1100");
		add("/pixel.gif", "P 1 1");
		add("/damaged.png", "not a picture");
		add("/empty.png", "");
		add("/icon.ico", "P 64 64");
		paths.push_back(home + "/icon.ico,2");
		paths.push_back(home + "/missing.png");
		add("/a.svg", "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"60\" height=\"30\"><rect x=\"5\" y=\"2\" width=\"40\" height=\"9\" fill=\"#f80\"/></svg>");
		add("/B.SVG", "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"33.5\" height=\"100.25\"><circle cx=\"15\" cy=\"20\" r=\"14\" fill=\"#08f\"/></svg>");
		add("/empty.svg", "<svg xmlns=\"http://www.w3.org/2000/svg\"></svg>");
		add("/damaged.svg", "zz");
		add("/book.pdf", "");
		add("/broken.pdf", "");
		add("/roms/snes/a.mp4", "");
		add("/roms/b.webm", "");
		add("/broken.mkv", "");
		writeArchive(home + "/c.cbz", { { "__MACOSX/a.jpg", "P 9 9" }, { "p2.jpg", "P 70 90" }, { "P1.JPG", "P 80 120" }, { "a.png", "P 5 5" } });
		writeArchive(home + "/none.cbz", { { "a.txt", "P 9 9" } });
		write(home + "/not.cbz", "zz");
		for (const char* name : { "/c.cbz", "/none.cbz", "/not.cbz" })
			paths.push_back(home + name);
		write(home + "/resources/button.svg", "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"10\" height=\"10\"><rect width=\"8\" height=\"5\" fill=\"#fff\"/></svg>");
		write(home + "/resources/frame.png", "P 20 20");
		paths.push_back(":/button.svg");
		paths.push_back(":/frame.png");
		paths.push_back(":/missing.png");
	}

	// The same picture on both sides
	struct Picture
	{
		std::shared_ptr<OldStore::TextureResource> before;
		EsTexture* now;
		std::vector<uint8_t> video;   // its pixels
	};

	class Round
	{
	public:
		Round() :
		    mStore(openStore())
		{
			for (const auto& cache : { "/old", "/new" })
				std::filesystem::remove_all(home + cache);
			OldStore::TextureResource::sTextureDataManager = std::make_unique<OldStore::TextureDataManager>();
			change();
		}

		~Round()
		{
			pause(false);
			settle();
			// Some are closed after the threads
			const size_t kept = mPictures.size() / 2;
			while (mPictures.size() > kept)
				close(0);
			es_textures_clear_queue(mStore);
			OldStore::TextureResource::clearQueue();
			compare("end");
			es_textures_close(mStore);
			while (!mPictures.empty())
				close(0);
			compareLogs(oldCard.log, newCard.log, "card after the end");
			OldStore::TextureResource::sTextureDataManager.reset();
			OldStore::TextureResource::sTextureMap.clear();
			if (!newCard.textures.empty() || !oldCard.textures.empty())
				fail("textures are left on the card");
		}

		void step()
		{
			const int what = mPictures.empty() ? 0 : below(20);
			if (what <= 2)
				open();
			else if (what <= 14)
				use(what);
			else if (what == 15)
				change();
			else if (what == 16)
				pause(!mIsPaused);
			else if (what == 17 && below(4) == 0)
			{
				mDone += " clear";
				es_textures_clear_queue(mStore);
				OldStore::TextureResource::clearQueue();
			}
			else if (what == 18)
			{
				mDone += " clean up";
				es_textures_clean_up(mStore);
				OldStore::TextureResource::cleanupVRAM();
			}
			else if (what == 19)
				close(below(static_cast<int>(mPictures.size())));
			settle();
			compare(mDone);
			mDone.clear();
		}

	private:
		static void fail(const std::string& why)
		{
			if (++failures <= 10)
				printf("FAILED %s\n", why.c_str());
		}

		static EsPictureLimit limit()
		{
			const auto length = []()
			{
				static const float LENGTHS[] = { 0, 1, 1.5f, 40, 100, 299.6f, 640, 2000 };
				return below(2) == 0 ? LENGTHS[below(std::size(LENGTHS))] : static_cast<float>(below(500)) + 0.25f;
			};
			return { length(), length(), below(3) == 0 };
		}

		static MaxSizeInfo old(const EsPictureLimit& limit) { return MaxSizeInfo(limit.width, limit.height, limit.covers); }

		void open()
		{
			const std::string path = below(8) == 0 ? "" : paths[below(static_cast<int>(paths.size()))];
			const EsTextureOptions options = { below(4) == 0, below(3) > 0, below(5) == 0, below(5) > 0 };
			const EsPictureLimit max = limit();
			const bool isLimited = below(3) > 0;
			const MaxSizeInfo oldMax = old(max);
			mDone += " open " + path + (options.isKept ? " kept" : "") + (options.isReadLater ? " later" : "") + (options.isSmooth ? " smooth" : "") + (options.isRepeated ? " repeated" : "");
			Picture picture;
			picture.before = std::make_shared<OldStore::TextureResource>(path, options.isRepeated, options.isSmooth, !options.isKept, options.isReadLater, isLimited ? &oldMax : nullptr);
			picture.now = es_texture_open(mStore, view(path), { options.isRepeated, options.isSmooth, options.isKept, options.isReadLater && world.isAsync }, isLimited ? &max : nullptr);
			mPictures.push_back(std::move(picture));
			mPaths.push_back(path);
		}

		void close(int index)
		{
			mDone += " close " + mPaths[index];
			es_texture_close(mPictures[index].now);
			mPictures.erase(mPictures.begin() + index);
			mPaths.erase(mPaths.begin() + index);
		}

		void use(int what)
		{
			const int index = below(static_cast<int>(mPictures.size()));
			auto& [before, now, video] = mPictures[index];
			mDone += " use " + std::to_string(what) + " " + mPaths[index];
			if (what <= 6)
			{
				// A thread could read it before the end of the call, on one side only
				const bool wasPaused = mIsPaused;
				pause(true);
				if (before->bind() != es_texture_bind(now))
					fail("bind " + mPaths[index]);
				if (!wasPaused)
					pause(false);
			}
			else if (what == 7)
			{
				before->reload(OldStore::TextureLoadMode::STANDARD);
				es_texture_ask(now);
			}
			else if (what <= 9)
			{
				const EsPictureLimit size = limit();
				before->rasterizeAt(static_cast<size_t>(size.width), static_cast<size_t>(size.height));
				es_texture_grow(now, { static_cast<float>(static_cast<size_t>(size.width)), static_cast<float>(static_cast<size_t>(size.height)) });
			}
			else if (what == 10)
				showIn(*before, now);
			else if (what == 11)
			{
				const bool isRequired = below(2) == 0;
				before->setRequired(isRequired);
				es_texture_set_required(now, isRequired);
			}
			else if (what == 12 && !mIsPaused)
			{
				if (before->unload() != es_texture_unload(now))
					fail("unload " + mPaths[index]);
			}
			else if (what == 13)
			{
				OldStore::TextureResource::cancelAsync(before);
				es_texture_cancel(now);
			}
			else if (what == 14)
				show(*before, now, video);
		}

		// The part of TextureResource::get() for a picture that is already shown
		static void showIn(OldStore::TextureResource& before, const EsTexture* now)
		{
			const EsPictureLimit max = limit();
			const MaxSizeInfo oldMax = old(max);
			es_texture_show_in(now, max);
			if (oldMax.empty() || !world.savesMemory)
				return;
			const auto data = before.mTextureData != nullptr ? before.mTextureData : before.sTextureDataManager->get(&before, OldStore::TextureLoadMode::NOLOAD);
			data->setMaxSize(oldMax);
			if (data->isLoaded() && !data->isMaxSizeValid())
			{
				data->releaseVRAM();
				data->releaseRAM();
				data->load();
			}
		}

		static void show(OldStore::TextureResource& before, const EsTexture* now, std::vector<uint8_t>& video)
		{
			if (below(3) == 0)
			{
				const std::string file = below(4) == 0 ? "" : "P " + std::to_string(1 + below(300)) + " 50";
				before.initFromMemory(file.data(), file.size());
				es_texture_replace(now, view(file));
				return;
			}
			// Some pictures of a video
			for (int i = below(4); i >= 0; --i)
			{
				const EsPixels size = { below(4) == 0 ? 48 : 32, 20 };
				video.assign(48 * 20 * 4, static_cast<uint8_t>(below(256)));
				before.updateFromExternalPixels(video.data(), size.width, size.height);
				es_texture_show(now, video.data(), size);
				if (before.mTextureData != nullptr && before.bind() != es_texture_bind(now))
					fail("bind a video");
			}
		}

		void change()
		{
			static const EsPixels SCREENS[] = { { 640, 480 }, { 320, 240 }, { 1000, 400 } };
			static OldDocuments documents;
			settle();
			world = { SCREENS[below(3)], below(4) > 0, below(4) > 0, below(3), below(6) == 0 };
			OldStore::TextureData::PdfHandler = below(6) == 0 ? nullptr : &documents;
		}

		void pause(bool isPaused)
		{
			mIsPaused = isPaused;
			es_textures_pause(mStore, isPaused);
			OldStore::TextureLoader::paused = isPaused;
			if (isPaused)
				return;
			// The old threads only went on with the next picture
			OldStore::TextureResource::sTextureDataManager->mLoader->mEvent.notify_all();
		}

		// Waits for the threads of both sides
		void settle()
		{
			while (!mIsPaused && (es_textures_queue_length(mStore) > 0 || OldStore::TextureResource::getQueueSize() > 0))
				std::this_thread::sleep_for(std::chrono::microseconds(20));
		}

		void compareLogs(std::vector<std::string>& before, std::vector<std::string>& now, const std::string& what)
		{
			for (size_t i = 0; i < std::max(before.size(), now.size()); ++i)
			{
				const std::string old = i < before.size() ? before[i] : "nothing";
				const std::string line = i < now.size() ? now[i] : "nothing";
				if (old != line)
				{
					fail(what + "\n  old: " + old + "\n  new: " + line);
					break;
				}
			}
			lines += now.size();
			before.clear();
			now.clear();
		}

		void compare(const std::string& what)
		{
			std::sort(oldReads.log.begin(), oldReads.log.end());
			std::sort(newReads.log.begin(), newReads.log.end());
			compareLogs(oldReads.log, newReads.log, "reads after" + what);
			compareLogs(oldCard.log, newCard.log, "card after" + what);

			for (size_t i = 0; i < mPictures.size(); ++i)
			{
				const auto& [before, now, video] = mPictures[i];
				const EsPixels size = es_texture_size(now);
				const EsArea own = es_texture_own_size(now);
				if (Vector2i(size.width, size.height) != before->getSize() || Vector2f(own.width, own.height) != before->getPhysicalSize() || es_texture_is_loaded(now) != before->isLoaded())
					fail("size of " + mPaths[i] + " after" + what);
				if (es_texture_is_drawing(now) != before->isScalable() || es_texture_is_repeated(now) != before->isTiled())
					fail("kind of " + mPaths[i] + " after" + what);
			}
			for (uint8_t type = 0; type < 4; ++type)
			{
				if (es_textures_memory(mStore, type) != OldStore::TextureResource::getTotalMemoryUsage(static_cast<OldStore::MemoryUsageType>(type)))
					fail("memory " + std::to_string(type) + " after" + what);
			}
			if (static_cast<int>(es_textures_queue_length(mStore)) != OldStore::TextureResource::getQueueSize())
				fail("queue after" + what);
		}

		EsTextures* mStore;
		std::vector<Picture> mPictures;
		std::vector<std::string> mPaths;
		std::string mDone;
		bool mIsPaused = false;

	public:
		static inline size_t lines = 0;
	};
}   // namespace

int main()
{
	const char* folder = getenv("TMPDIR");
	home = std::string(folder != nullptr ? folder : "/tmp") + "/es-texture-store-" + std::to_string(getpid());
	writeFiles();
	for (int i = 0; i < 700 && failures == 0; ++i)
	{
		Round round;
		for (int j = 0; j < 120 && failures == 0; ++j)
			round.step();
	}
	std::filesystem::remove_all(home);
	if (failures > 0)
	{
		printf("%d failures\n", failures);
		return 1;
	}
	printf("OK: the same as the C++ code, %zu lines\n", Round::lines);
	return 0;
}
