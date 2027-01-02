#pragma once
// The C++ code that es-utils/src/texture_store replaced: TextureData*.cpp, TextureDataManager.cpp, TextureLoader.cpp,
// TextureResource*.cpp and StringListLock.cpp. What it asks of ES is in OldStoreParts.h.

#include "OldStoreParts.h"

namespace OldStore
{
namespace Utils
{
	typedef std::map<std::string, std::pair<int, std::mutex*>> StringListLockType;

	class StringListLock
	{
	public:
		StringListLock(StringListLockType& set, const std::string& name);
		~StringListLock();

	public:
		static std::mutex mGlobalSetLock;

		std::string mName;
		std::mutex* mMutex;
		StringListLockType* mMap;
	};

}

namespace Utils
{
	std::mutex StringListLock::mGlobalSetLock;

	StringListLock::StringListLock(StringListLockType& set, const std::string& name)
	{
		mName = name;
		mMap = &set;

		// Locked block
		{
			std::unique_lock<std::mutex> lock(mGlobalSetLock);

			auto it = mMap->find(name);
			if (it == mMap->cend())
			{
				mMutex = new std::mutex();
				(*mMap)[name] = std::pair<int, std::mutex*>(1, mMutex);
			}
			else
			{
				it->second.first++;
				mMutex = it->second.second;
			}
		}


		if (mMutex != nullptr)
			mMutex->lock();
	}

	StringListLock::~StringListLock()
	{
		// Locked block
		{
			std::unique_lock<std::mutex> lock(mGlobalSetLock);

			auto it = mMap->find(mName);
			if (it != mMap->cend())
			{
				it->second.first--;
				if (it->second.first <= 0)
				{
					mMutex->unlock();
					delete mMutex;

					mMap->erase(it);
					return;
				}
			}
		}

		mMutex->unlock();
		mMutex = nullptr;

		mMap = nullptr;
	}
}
class TextureDataManager;
class TextureData;
class TextureResource;

enum class MemoryUsageType { Allocated, VRAM, RAM, Estimated };
enum class TextureLoadMode { STANDARD, NOLOAD, MOVETOTOPONLY, LOADNOMOVETOTOP };

class TextureLoader
{
public:
	TextureLoader(TextureDataManager* mgr);
	~TextureLoader();

	void load(std::shared_ptr<TextureData> textureData);
	bool remove(std::shared_ptr<TextureData> textureData);
	void clearQueue();
	int getQueueSize();

	static std::atomic<bool> paused;

	void threadProc();

	std::set<std::shared_ptr<TextureData>> 											mProcessingTextureDataQ;
	std::list<std::shared_ptr<TextureData>> 										mTextureDataQ;
	std::set<std::shared_ptr<TextureData>> 											mTextureDataQSet;

	std::vector<std::thread>	mThreads;
	std::mutex					mLoaderLock;
	std::condition_variable		mEvent;
	std::atomic<bool>			mExit;

};

//
// This class manages the loading and unloading of textures
//
// When textures are added, the texture data is just stored as-is. The texture
// data should only have been constructed and not loaded for this to work correctly.
// When the get() function is called it indicates that a texture wants to be used so
// at this point the texture data is loaded (via a call to load()).
//
// Once the load is complete (which may not be on the first call to get() if the
// data is loaded in a background thread) then the get() function call uploadAndBind()
// to upload to VRAM if necessary and bind the texture. This is followed by a call
// to releaseRAM() which frees the memory buffer if the texture can be reloaded from
// disk if needed again
//
class TextureDataManager
{
public:
	TextureDataManager();
	~TextureDataManager();

	std::shared_ptr<TextureData> add(const TextureResource* key, bool tiled, bool linear);

	// The texturedata being removed may be loading in a different thread. However it will
	// be referenced by a smart point so we only need to remove it from our array and it
	// will be deleted when the other thread has finished with it
	void remove(const TextureResource* key);

	void cancelAsync(const TextureResource* key);
	std::shared_ptr<TextureData> get(const TextureResource* key, TextureLoadMode enableLoading = TextureLoadMode::STANDARD);
	bool bind(const TextureResource* key);

	// Get the total size of all committed textures (in VRAM) in bytes
	size_t	getTotalMemoryUsage(MemoryUsageType type = MemoryUsageType::Allocated);

	// Load a texture, freeing resources as necessary to make space
	void load(const std::shared_ptr<TextureData>& tex, bool block = false);

	void clearQueue();
	int getQueueSize();

	void cleanupVRAM();

public:

	std::shared_ptr<TextureData> getBlankTexture();

	// Goes back to this size, without the textures not used for long
	void release(MemoryUsageType type, size_t limit);

	std::chrono::steady_clock::time_point mLastCleanup;
	std::recursive_mutex	mMutex;

	std::list<std::shared_ptr<TextureData> >												mTextures;
	std::unordered_map<const TextureResource*, std::list<std::shared_ptr<TextureData> >::const_iterator > 	mTextureLookup;
	std::shared_ptr<TextureData>															mBlank;
	TextureLoader*																			mLoader;
};
// Rasterization and VRAM policy shared by the TextureData translation units.
#define DPI 96
#define OPTIMIZEVRAM Settings::getInstance()->getBool("OptimizeVRAM")

class TextureResource;

// Decodes PDF pages when the optional PDF backend is available. The texture
// cache only calls it for files with a .pdf extension.
class IPdfHandler
{
  public:
	virtual std::string extractPdfPage(const std::string& fileName, int page, int dpi) = 0;   // the picture of the page, empty if it cannot be read
};

// Decoded pixel buffer for one image, plus the GPU texture uploaded from it.
// The manager moves instances between RAM and VRAM; the mutex protects the
// buffer because unloading can happen on the texture manager thread.
class TextureData
{
  public:
	static IPdfHandler* PdfHandler;

	TextureData(bool tile, bool linear);
	~TextureData();

	// These functions populate mDataRGBA but do not upload the texture to VRAM

	//!!!! Needs to be canonical path. Caller should check for duplicates before calling this
	void initFromPath(const std::string& path);
	bool initSVGFromMemory(const unsigned char* fileData, size_t length);
	bool initImageFromMemory(const unsigned char* fileData, size_t length, int subImageIndex = -1);
	bool initFromRGBA(unsigned char* dataRGBA, size_t width, size_t height, bool copyData = true);

	// Read the data into memory if necessary
	bool load();
	bool loadFromCbz();
	bool loadFromPdf(int pageIndex = 1);
	bool loadFromVideo();

	bool isLoaded();

	// A picture that cannot be read is asked again at every frame: it is only tried again after a while
	void delayNextTry()
	{
		mNextTry = std::chrono::steady_clock::now() + std::chrono::seconds(5);
	}
	bool isDelayed() const
	{
		return std::chrono::steady_clock::now() < mNextTry.load();
	}

	// Releases RAM and VRAM once a decode in progress is over: false if nothing was loaded
	bool unload();

	// Upload the texture to VRAM if necessary and bind. Returns true if bound ok or
	// false if either not loaded
	bool uploadAndBind();

	// Release the texture from VRAM
	void releaseVRAM();

	// Release the texture from conventional RAM
	void releaseRAM();

	// Get the amount of memory used by this texture.
	size_t getMemoryUsage(MemoryUsageType type = MemoryUsageType::Allocated);

	Vector2i getSize() const
	{
		std::unique_lock<std::mutex> lock(mMutex);
		return mSize;
	}
	Vector2f getPhysicalSize() const
	{
		std::unique_lock<std::mutex> lock(mMutex);
		return mPhysicalSize;
	}

	bool rasterizeAt(float width, float height);

	bool tiled()
	{
		return mTile;
	}

	void setMaxSize(const MaxSizeInfo& maxSize);
	bool isMaxSizeValid();

	inline const std::string& getPath()
	{
		return mPath;
	};

	bool updateFromExternalRGBA(unsigned char* dataRGBA, size_t width, size_t height);

	inline bool isRequired()
	{
		return mRequired;
	};
	void setRequired(bool value)
	{
		mRequired = value;
	};

	inline bool isDynamic()
	{
		return mDynamic;
	};
	void setDynamic(bool value)
	{
		mDynamic = value;
	};

	inline bool isReloadable()
	{
		return mReloadable;
	};

	bool isScalable()
	{
		std::unique_lock<std::mutex> lock(mMutex);
		return mScalable;
	}
	void setScalable(bool value)
	{
		std::unique_lock<std::mutex> lock(mMutex);
		mScalable = value;
	}

  public:
	bool needsMipmaps() const;   // it takes them with it on the card

	bool mRequired;

	mutable std::mutex mMutex;
	// Held while an image decodes, outside mMutex: rendering and VRAM cleanup do not wait for it
	std::mutex mImageLoadMutex;
	bool mTile;
	bool mLinear;
	std::string mPath;
	unsigned int mTextureID;
	unsigned char* mDataRGBA;
	bool mReloadable;
	bool mDynamic;
	bool mMipmapped;

	MaxSizeInfo mMaxSize;

	Vector2i mSize;
	Vector2f mPhysicalSize;

	bool mScalable;
	Vector2f mScalableMinimumSize;

	bool mIsExternalDataRGBA;
	std::atomic<std::chrono::steady_clock::time_point> mNextTry{};
};
// An OpenGL texture.
// Automatically recreates the texture with renderer deinit/reinit.
class TextureResource : public IReloadable
{
public:
	TextureResource(const std::string& path, bool tile, bool linear, bool dynamic, bool allowAsync, const MaxSizeInfo* maxSize = nullptr);

public:
	static void cancelAsync(std::shared_ptr<TextureResource> texture);

	static std::shared_ptr<TextureResource> get(const std::string& path, bool tile = false, bool linear = false, bool forceLoad = false, bool dynamic = true, bool asReloadable = true, const MaxSizeInfo* maxSize = nullptr, const std::string& shareId = "");
	static void cleanupTextureResourceCache();

	void updateFromExternalPixels(unsigned char* dataRGBA, size_t width, size_t height);
	void initFromMemory(const char* file, size_t length);

	// For scalable source images in textures we want to set the resolution to rasterize at
	void rasterizeAt(size_t width, size_t height);

	const Vector2i getSize() const;
	const Vector2f getPhysicalSize() const;

	virtual ~TextureResource();

	bool isLoaded() const;
	bool isTiled() const;
	void setRequired(bool value) const;
	bool isScalable() const;

	bool bind();

	static size_t getTotalMemoryUsage(MemoryUsageType type = MemoryUsageType::Allocated); // returns an approximation of memory used by textures
	size_t getMemoryUsage(MemoryUsageType type = MemoryUsageType::Allocated);

	bool unload() override;
	void reload() override { reload(TextureLoadMode::STANDARD); }

	void reload(TextureLoadMode mode);

	static void clearQueue();
	static int getQueueSize();

	static void cleanupVRAM();

public:
	// mTextureData is used for textures that are not loaded from a file - these ones
	// are permanently allocated and cannot be loaded and unloaded based on resources
	std::shared_ptr<TextureData>		mTextureData;

	// The texture data manager manages loading and unloading of filesystem based textures
	static std::unique_ptr<TextureDataManager> sTextureDataManager;   // a test makes a new one
	bool							mForceLoad;

	typedef std::tuple<std::string, bool, bool, std::string> TextureKeyType;
	static std::map< TextureKeyType, std::weak_ptr<TextureResource> > sTextureMap; // map of textures, used to prevent duplicate textures
	static std::set<TextureResource*> 	sNonDynamicTextureResources;
};
IPdfHandler* TextureData::PdfHandler = nullptr;

TextureData::TextureData(bool tile, bool linear)
    : mTile(tile), mLinear(linear), mTextureID(0), mDataRGBA(nullptr), mReloadable(false), mDynamic(true), mMipmapped(false),
      mMaxSize(MaxSizeInfo::Empty),
      mSize(Vector2i::Zero()), mPhysicalSize(Vector2f::Zero()), mScalable(false)
{
	mIsExternalDataRGBA = false;
	mRequired = false;
}

TextureData::~TextureData()
{
	releaseVRAM();
	releaseRAM();
}

// Not for what is updated every frame: video, external pixels, fonts, and render targets
bool TextureData::needsMipmaps() const
{
	const bool isKept = mReloadable && !mIsExternalDataRGBA && mLinear && !mTile;
	return es_texture_needs_smaller_copies(Utils::RustText::view(mPath), { mSize.x(), mSize.y() }, isKept);
}

size_t TextureData::getMemoryUsage(MemoryUsageType type)
{
	std::unique_lock<std::mutex> lock(mMutex);

	return es_texture_memory({ { mSize.x(), mSize.y() }, mDataRGBA != nullptr, mTextureID != 0, mMipmapped, needsMipmaps() }, static_cast<uint8_t>(type));
}

bool TextureData::isLoaded()
{
	std::unique_lock<std::mutex> lock(mMutex);
	if (mDataRGBA || (mTextureID != 0))
		return true;

	return false;
}

bool TextureData::uploadAndBind()
{
	// See if it's already been uploaded
	std::unique_lock<std::mutex> lock(mMutex);

	if (mTextureID != 0)
		Renderer::bindTexture(mTextureID);
	else
	{
		// Make sure we're ready to upload
		if (mSize.empty() || mDataRGBA == nullptr)
		{
			Renderer::bindTexture(mTextureID);
			return false;
		}

		const bool useMipmaps = needsMipmaps();
		mTextureID = useMipmaps
		    ? Renderer::createMipmappedTexture(Renderer::Texture::RGBA, mLinear, mTile, mSize.x(), mSize.y(), mDataRGBA)
		    : Renderer::createTexture(Renderer::Texture::RGBA, mLinear, mTile, mSize.x(), mSize.y(), mDataRGBA);
		if (mTextureID == 0)
			return false;
		mMipmapped = useMipmaps;

		if (mDataRGBA != nullptr && !mIsExternalDataRGBA)
			delete[] mDataRGBA;

		mDataRGBA = nullptr;
	}

	return true;
}

bool TextureData::unload()
{
	std::lock_guard<std::mutex> loadLock(mImageLoadMutex);
	if (!isLoaded())
		return false;

	releaseVRAM();
	releaseRAM();
	return true;
}

void TextureData::releaseVRAM()
{
	std::unique_lock<std::mutex> lock(mMutex);
	if (mTextureID != 0)
	{
		Renderer::destroyTexture(mTextureID);
		mTextureID = 0;
		mMipmapped = false;
	}
}

void TextureData::releaseRAM()
{
	std::unique_lock<std::mutex> lock(mMutex);

	if (mDataRGBA != nullptr && !mIsExternalDataRGBA)
		delete[] mDataRGBA;

	mDataRGBA = 0;
}
// The size a texture is decoded at.
//
// Components ask for the size they display a texture at: setMaxSize() before the
// decode, rasterizeAt() once the texture is in use. With OptimizeVRAM, bitmaps
// decode no larger than the largest request; SVGs always rasterize at the
// requested size. A larger request on a loaded texture reloads it, outside the
// lock. Before the first decode, a request only raises the pending size, and a
// smaller one never replaces a larger one: the decode thread reads it once, under
// the lock (see initImageFromMemory and initSVGFromMemory).
//
// The rules are in Rust: rust/es-utils/src/textures.rs.

static EsPictureLimit limitOf(const MaxSizeInfo& maxSize)
{
	return { maxSize.x(), maxSize.y(), maxSize.externalZoom() };
}

void TextureData::setMaxSize(const MaxSizeInfo& maxSize)
{
	std::unique_lock<std::mutex> lock(mMutex);

	// Always record the display size, even without OptimizeVRAM: SVG needs it to pick its raster size
	if (es_texture_takes_limit({ mPhysicalSize.x(), mPhysicalSize.y() }, limitOf(mMaxSize), limitOf(maxSize)))
		mMaxSize = maxSize;
}

bool TextureData::isMaxSizeValid()
{
	std::unique_lock<std::mutex> lock(mMutex);

	return !OPTIMIZEVRAM || es_texture_has_enough_pixels({ mSize.x(), mSize.y() }, { mPhysicalSize.x(), mPhysicalSize.y() }, limitOf(mMaxSize));
}

bool TextureData::rasterizeAt(float width, float height)
{
	std::unique_lock<std::mutex> lock(mMutex);

	const bool loaded = mDataRGBA || mTextureID != 0;
	if (mScalable)
	{
		// An SVG can receive a request before its first pixels are ready, or one that is larger than the SVG loaded
		const Vector2f size = loaded ? mPhysicalSize : mScalableMinimumSize;
		EsArea next = { mScalableMinimumSize.x(), mScalableMinimumSize.y() };
		if (!es_texture_grow_drawing({ size.x(), size.y() }, { width, height }, &next))
			return false;

		mScalableMinimumSize = Vector2f(next.width, next.height);
	}
	else
	{
		EsPictureLimit limit = limitOf(mMaxSize);
		const EsPixels screen = { Renderer::getScreenWidth(), Renderer::getScreenHeight() };
		if (!OPTIMIZEVRAM || !es_texture_grow_picture({ mSize.x(), mSize.y() }, { mPhysicalSize.x(), mPhysicalSize.y() }, { width, height }, screen, &limit))
			return false;

		mMaxSize = MaxSizeInfo(limit.width, limit.height, limit.covers);
	}

	// The first decode will use it
	if (!loaded)
		return true;

	LOG(LogDebug) << "Requested image size too small. Reloading image from (" << mSize.x() << ", " << mSize.y() << ") to (" << width << ", " << height << ")";

	lock.unlock();
	releaseVRAM();
	releaseRAM();
	load();

	return isLoaded();
}
void TextureData::initFromPath(const std::string& path)
{
	// Just set the path. It will be loaded later
	mPath = path;
	// Only textures with paths are reloadable
	mReloadable = true;
}

// The size an SVG is drawn at: the last rasterizeAt request, else its own size grown to fit maxSize
static EsArea svgSourceSize(const EsArea& own, Vector2f scalableMinimumSize, const EsPictureLimit* limit)
{
	const EsArea asked = { scalableMinimumSize.x(), scalableMinimumSize.y() };
	return es_drawing_size(own, scalableMinimumSize.empty() ? nullptr : &asked, limit);
}

bool TextureData::initSVGFromMemory(const unsigned char* fileData, size_t length)
{
	// Parsing and rasterizing hold only the load lock: mMutex is taken to read the requested
	// sizes, then to publish the pixels
	std::lock_guard<std::mutex> imageLoadLock(mImageLoadMutex);
	if (isLoaded())
		return true;

	// nsvgParse expects a modifiable, null-terminated string
	std::unique_ptr<char[]> copy(new (std::nothrow) char[length + 1]);
	if (!copy)
		return false;

	memcpy(copy.get(), fileData, length);
	copy[length] = '\0';

	std::unique_ptr<NSVGimage, decltype(&nsvgDelete)> svgImage(nsvgParse(copy.get(), "px", DPI), nsvgDelete);
	if (!svgImage)
	{
		LOG(LogError) << "Error parsing SVG image.";
		return false;
	}

	if (svgImage->width == 0 || svgImage->height == 0)
		return false;

	Vector2f scalableMinimumSize;
	MaxSizeInfo maxSize = MaxSizeInfo::Empty;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		if (mDataRGBA || mTextureID != 0)
			return true;

		scalableMinimumSize = mScalableMinimumSize;
		maxSize = mMaxSize;
	}

	const EsArea own = { svgImage->width, svgImage->height };
	const EsPictureLimit limit = { maxSize.x(), maxSize.y(), maxSize.externalZoom() };
	const EsPictureLimit* usedLimit = maxSize.empty() ? nullptr : &limit;
	const EsArea source = svgSourceSize(own, scalableMinimumSize, usedLimit);
	// The pixels it is rasterized to: never larger than the screen
	const EsPixels size = es_drawing_pixels(own, source, usedLimit, { Renderer::getScreenWidth(), Renderer::getScreenHeight() });
	const size_t width = size.width;
	const size_t height = size.height;
	if (width == 0 || height == 0)
	{
		LOG(LogError) << "Error parsing SVG image size.";
		return false;
	}

	std::unique_ptr<unsigned char[]> dataRGBA(new (std::nothrow) unsigned char[width * height * 4]);
	if (!dataRGBA)
		return false;

	double scale = ((float)((int)height)) / svgImage->height;
	double scaleV = ((float)((int)width)) / svgImage->width;
	if (scaleV < scale)
		scale = scaleV;

	std::unique_ptr<NSVGrasterizer, decltype(&nsvgDeleteRasterizer)> rast(nsvgCreateRasterizer(), nsvgDeleteRasterizer);
	if (!rast)
		return false;

	nsvgRasterize(rast.get(), svgImage.get(), 0, 0, scale, dataRGBA.get(), (int)width, (int)height, (int)width * 4);
	ImageIO::flipPixelsVert(dataRGBA.get(), width, height);

	LOG(LogDebug) << "TextureData::initSVGFromMemory " << mPath << " rasterized at " << width << "x" << height
	              << " (intrinsic " << svgImage->width << "x" << svgImage->height << ", maxSize " << maxSize.x() << "x" << maxSize.y() << ")";

	std::lock_guard<std::mutex> lock(mMutex);
	if (mDataRGBA || mTextureID != 0)
		return true;

	// a newer rasterizeAt request stays for the next load
	mPhysicalSize = Vector2f(source.width, source.height);
	if (mScalableMinimumSize == scalableMinimumSize && mMaxSize.size() == maxSize.size() && mMaxSize.externalZoom() == maxSize.externalZoom())
		mScalableMinimumSize = mPhysicalSize;
	mSize = Vector2i(width, height);
	mDataRGBA = dataRGBA.release();
	return true;
}

bool TextureData::initImageFromMemory(const unsigned char* fileData, size_t length, int subImageIndex)
{
	if (length == 0)
		return false;

	// Decoding holds only the load lock, with the requested bounds read once
	std::lock_guard<std::mutex> imageLoadLock(mImageLoadMutex);

	// Don't load images greater than screen resolution
	MaxSizeInfo maxSize(Renderer::getScreenWidth(), Renderer::getScreenHeight(), false);
	{
		std::lock_guard<std::mutex> lock(mMutex);
		if (mDataRGBA || mTextureID != 0)
			return true;

		if (OPTIMIZEVRAM && es_texture_uses_limit({ mMaxSize.x(), mMaxSize.y(), mMaxSize.externalZoom() }, { Renderer::getScreenWidth(), Renderer::getScreenHeight() }))
			maxSize = mMaxSize;
	}

	size_t width, height;
	Vector2i size;
	Vector2i physicalSize;
	std::unique_ptr<unsigned char[]> imageRGBA(ImageIO::loadFromMemoryRGBA32((const unsigned char*)(fileData), length, width, height, &maxSize, &physicalSize, &size, subImageIndex));
	if (!imageRGBA)
	{
		LOG(LogError) << "Could not initialize texture from memory, invalid data!  (file path: " << mPath << ", data ptr: " << (size_t)fileData << ", reported size: " << length << ")";
		return false;
	}

	std::lock_guard<std::mutex> lock(mMutex);
	if (mDataRGBA || mTextureID != 0)
		return true;

	mPhysicalSize = Vector2f(physicalSize.x(), physicalSize.y());
	mSize = size.empty() ? physicalSize : size;
	mScalable = false;
	mIsExternalDataRGBA = false;
	mDataRGBA = imageRGBA.release();
	return true;
}

bool TextureData::initFromRGBA(unsigned char* dataRGBA, size_t width, size_t height, bool copyData)
{
	// If already initialised then don't read again
	std::unique_lock<std::mutex> lock(mMutex);

	if (mIsExternalDataRGBA)
	{
		mIsExternalDataRGBA = false;
		mDataRGBA = nullptr;
	}

	if (mDataRGBA)
		return true;

	if (copyData)
	{
		// Take a copy
		mDataRGBA = new unsigned char[width * height * 4];
		memcpy(mDataRGBA, dataRGBA, width * height * 4);
	}
	else
		mDataRGBA = dataRGBA;

	mSize = Vector2i(width, height);

	if (copyData)
		mPhysicalSize = Vector2f(mSize.x(), mSize.y());

	return true;
}

bool TextureData::updateFromExternalRGBA(unsigned char* dataRGBA, size_t width, size_t height)
{
	std::unique_lock<std::mutex> lock(mMutex);

	if (!mIsExternalDataRGBA && mDataRGBA != nullptr)
		delete[] mDataRGBA;

	const bool dimensionsChanged = mSize.x() != static_cast<int>(width) || mSize.y() != static_cast<int>(height);

	mIsExternalDataRGBA = true;
	mDataRGBA = dataRGBA;
	mSize = Vector2i(width, height);
	mPhysicalSize = Vector2f(width, height);

	if (mTextureID != 0)
	{
		if (dimensionsChanged || mMipmapped)
		{
			Renderer::destroyTexture(mTextureID);
			mTextureID = Renderer::createTexture(Renderer::Texture::RGBA, mLinear, mTile, width, height, mDataRGBA);
			mMipmapped = false;
		}
		else
			Renderer::updateTexture(mTextureID, Renderer::Texture::RGBA, 0, 0, width, height, mDataRGBA);
	}

	return true;
}

// Avoid multiple extraction in the same file at the same time
Utils::StringListLockType mImageExtractorLock;

bool TextureData::loadFromVideo()
{
	Utils::StringListLock lock(mImageExtractorLock, mPath);

	auto val = Utils::FileSystem::createRelativePath(Utils::FileSystem::changeExtension(mPath, ".jpg"), Paths::getHomePath(), true);
	val = Utils::String::replace(val, "~/../", "./");

	std::string localFile = Utils::FileSystem::resolveRelativePath(val, Paths::getCachePath() + "/videothumbs/", true);

	if (Utils::FileSystem::exists(localFile))
	{
		auto date = Utils::FileSystem::getFileCreationDate(localFile);
		auto duration = Utils::Time::DateTime::now().elapsedSecondsSince(date);
		if (duration > 62 * 86400)   // 2 months
			Utils::FileSystem::removeFile(localFile);
	}

	if (!Utils::FileSystem::exists(localFile))
	{
		Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(localFile));

		// libvlc
		if (!saveVideoPicture(mPath, localFile))
			return false;
	}

	if (Utils::FileSystem::exists(localFile))
	{
		std::shared_ptr<ResourceManager>& rm = ResourceManager::getInstance();
		const ResourceData& data = rm->getFileData(localFile);
		return initImageFromMemory((const unsigned char*)data.ptr.get(), data.length);
	}

	return false;
}

bool TextureData::loadFromPdf(int pageIndex)
{
	if (PdfHandler == nullptr)
		return false;

	Utils::StringListLock lock(mImageExtractorLock, mPath);

	int dpi = 48;

	if (OPTIMIZEVRAM)
	{
		std::lock_guard<std::mutex> sizeLock(mMutex);
		if (!mMaxSize.empty())
			dpi = (int)Math::clamp(32, 300, mMaxSize.y() / 6);
	}

	const std::string file = PdfHandler->extractPdfPage(mPath, pageIndex, dpi);
	if (file.empty())
		return false;

	const ResourceData data = ResourceManager::getInstance()->getFileData(file);
	Utils::FileSystem::removeFile(file);
	return initImageFromMemory(data.ptr.get(), data.length);
}

bool TextureData::loadFromCbz()
{
	Utils::StringListLock lock(mImageExtractorLock, mPath);

	Utils::Zip::ZipFile zipFile;
	if (!zipFile.load(mPath))
		return false;

	const std::vector<std::string> names = zipFile.namelist();
	const int cover = es_comic_cover(names);
	if (cover < 0)
		return false;

	std::vector<unsigned char> page;
	Utils::Zip::zip_callback add = [](void* out, uint64_t, const void* data, size_t size)
	{
		const auto* bytes = static_cast<const unsigned char*>(data);
		auto* page = static_cast<std::vector<unsigned char>*>(out);
		page->insert(page->end(), bytes, bytes + size);
		return size;
	};

	zipFile.readBuffered(names.at(cover), add, &page);
	return !page.empty() && initImageFromMemory(page.data(), page.size());
}

bool TextureData::load()
{
	// Need to load. See if there is a file
	if (mPath.empty())
		return false;

	LOG(LogDebug) << "TextureData::load " << mPath;
	const EsTextureSource source = es_texture_source(Utils::RustText::view(mPath));
	setScalable(source.kind == EsTextureKind::Drawing);

	switch (source.kind)
	{
	case EsTextureKind::Comic:
		return loadFromCbz();
	case EsTextureKind::Document:
		return PdfHandler != nullptr && loadFromPdf();
	case EsTextureKind::Video:
		return loadFromVideo();
	default:
		break;
	}

	const std::string path = mPath.substr(0, source.length);
	const ResourceData& data = ResourceManager::getInstance()->getFileData(path);
	if (data.length == 0)
		return false;

	if (source.kind == EsTextureKind::Drawing)
		return initSVGFromMemory((const unsigned char*)data.ptr.get(), data.length);

	return initImageFromMemory((const unsigned char*)data.ptr.get(), data.length, source.index);
}
TextureDataManager::TextureDataManager()
{
	mLoader = new TextureLoader(this);
}

TextureDataManager::~TextureDataManager()
{
	delete mLoader;
}

std::shared_ptr<TextureData> TextureDataManager::add(const TextureResource* key, bool tiled, bool linear)
{
	std::unique_lock<std::recursive_mutex> lock(mMutex);

	// Find the entry in the list
	auto it = mTextureLookup.find(key);
	if (it != mTextureLookup.cend())
	{
		// Remove the list entry
		mTextures.erase((*it).second);
		// And the lookup
		mTextureLookup.erase(it);
	}

	std::shared_ptr<TextureData> data = std::make_shared<TextureData>(tiled, linear);
	mTextures.push_front(data);
	mTextureLookup[key] = mTextures.cbegin();

	return data;
}

void TextureDataManager::remove(const TextureResource* key)
{
	std::unique_lock<std::recursive_mutex> lock(mMutex);

	// Find the entry in the list
	auto it = mTextureLookup.find(key);
	if (it != mTextureLookup.cend())
	{
		// Remove the list entry
		mTextures.erase((*it).second);
		// And the lookup
		mTextureLookup.erase(it);
	}
}

void TextureDataManager::cancelAsync(const TextureResource* key)
{
	std::unique_lock<std::recursive_mutex> lock(mMutex);

	auto it = mTextureLookup.find(key);
	if (it != mTextureLookup.cend())
		mLoader->remove(*(*it).second);
}

std::shared_ptr<TextureData> TextureDataManager::get(const TextureResource* key, TextureLoadMode enableLoading)
{
	std::unique_lock<std::recursive_mutex> lock(mMutex);

	// If it's in the cache then we want to remove it from it's current location and
	// move it to the top
	std::shared_ptr<TextureData> tex;
	auto it = mTextureLookup.find(key);
	if (it != mTextureLookup.cend())
	{
		tex = *(*it).second;

		if (enableLoading == TextureLoadMode::NOLOAD)
			return tex;

		if (mTextures.cbegin() != (*it).second)
		{
			// Remove the list entry
			mTextures.erase((*it).second);
			// Put it at the top
			mTextures.push_front(tex);
			// Store it back in the lookup
			mTextureLookup[key] = mTextures.cbegin();
		}

		// Make sure it's loaded or queued for loading
		if (enableLoading != TextureLoadMode::MOVETOTOPONLY && !tex->isLoaded())
		{
			// lock.unlock();
			load(tex);
		}
	}

	return tex;
}

bool TextureDataManager::bind(const TextureResource* key)
{
	std::shared_ptr<TextureData> tex = get(key);
	bool bound = false;
	if (tex != nullptr)
		bound = tex->uploadAndBind();
	if (!bound)
		getBlankTexture()->uploadAndBind();
	return bound;
}

size_t TextureDataManager::getTotalMemoryUsage(MemoryUsageType type)
{
	std::unique_lock<std::recursive_mutex> lock(mMutex);

	size_t total = 0;

	for (const auto& tex : mTextures)
		total += tex->getMemoryUsage(type);

	return total;
}

void TextureDataManager::release(MemoryUsageType type, size_t limit)
{
	// From the last one that was used
	const std::vector<std::shared_ptr<TextureData>> textures(mTextures.cbegin(), mTextures.cend());
	std::vector<size_t> sizes;
	for (const auto& tex : textures)
		sizes.push_back(tex->isReloadable() && !tex->isRequired() && tex->isLoaded() ? tex->getMemoryUsage(type) : 0);

	std::vector<size_t> released;
	es_textures_to_release({ sizes.data(), sizes.size() }, TextureResource::getTotalMemoryUsage(type), limit, &released, [](void* out, size_t index)
	    { static_cast<std::vector<size_t>*>(out)->push_back(index); });

	for (size_t index : released)
	{
		const auto& tex = textures.at(index);
		LOG(LogDebug) << "Cleanup memory\tReleased : " << tex->getPath() << ", " << tex->getSize().x() << "x" << tex->getSize().y();

		if (type != MemoryUsageType::RAM)
			tex->releaseVRAM();

		tex->releaseRAM();
	}
}

void TextureDataManager::cleanupVRAM()
{
	const auto now = std::chrono::steady_clock::now();
	if (now - mLastCleanup < std::chrono::milliseconds(500))
		return;

	mLastCleanup = now;

	std::unique_lock<std::recursive_mutex> lock(mMutex);

	release(MemoryUsageType::Allocated, (size_t)Settings::getInstance()->getInt("MaxVRAM") * 1024 * 1024);

	// On x86 platforms, perform cleanup on textures stored in RAM, limit to 250Mb
	if (sizeof(void*) == 4)
		release(MemoryUsageType::RAM, (size_t)250 * 1024 * 1024);
}

void TextureDataManager::load(const std::shared_ptr<TextureData>& tex, bool block)
{
	// See if it's already loaded
	if (tex->isLoaded() && !tex->isMaxSizeValid() && tex->getMemoryUsage(MemoryUsageType::Allocated) > 0)
	{
		tex->releaseVRAM();
		tex->releaseRAM();

		block = true;   // Reload instantly or other instances will fade again
	}

	mLoader->remove(tex);

	if (!block)
		mLoader->load(tex);
	else
		tex->load();
}

void TextureDataManager::clearQueue()
{
	mBlank = nullptr;

	if (mLoader != nullptr)
		mLoader->clearQueue();
}

int TextureDataManager::getQueueSize()
{
	return mLoader ? mLoader->getQueueSize() : 0;
}

std::shared_ptr<TextureData> TextureDataManager::getBlankTexture()
{
	if (mBlank == nullptr)
	{
		mBlank = std::make_shared<TextureData>(false, false);

		int size = 8;
		unsigned char* data = new unsigned char[size * size * 4];
		for (int i = 0; i < size * size; ++i)
		{
			data[i * 4] = 0;
			data[i * 4 + 1] = 0;
			data[i * 4 + 2] = 0;
			data[i * 4 + 3] = 0;
		}

		mBlank->initFromRGBA(data, size, size);
	}

	return mBlank;
}
// Worker pool that decodes textures off the main thread. Each request is kept
// in both a queue and a set: the queue preserves load order while the set makes
// duplicate checks and removals O(log n). Items being decoded move to
// mProcessingTextureDataQ so they cannot be queued twice.
TextureLoader::TextureLoader(TextureDataManager* mgr)
    : mExit(false)
{
	int num_threads = std::thread::hardware_concurrency() / 2;
	if (num_threads < 2)
		num_threads = 2;

	for (int i = 0; i < num_threads; i++)
		mThreads.push_back(std::thread(&TextureLoader::threadProc, this));
}

TextureLoader::~TextureLoader()
{
	// Just abort any waiting texture
	clearQueue();

	// Exit the thread
	mExit = true;
	mEvent.notify_all();

	for (std::thread& t : mThreads)
		t.join();
}

void TextureLoader::threadProc()
{
	while (true)
	{
		// Wait for an event to say there is something in the queue
		std::unique_lock<std::mutex> lock(mLoaderLock);
		mEvent.wait(lock, [this]()
		    { return !paused && (mExit || !mTextureDataQ.empty()); });

		if (mExit)
			break;

		if (!mTextureDataQ.empty())
		{
			std::shared_ptr<TextureData> textureData = mTextureDataQ.front();

			mTextureDataQ.pop_front();
			mTextureDataQSet.erase(textureData);

			if (textureData && !textureData->isLoaded())
			{
				mProcessingTextureDataQ.insert(textureData);

				lock.unlock();

				try
				{
					if (!textureData->load())
						textureData->delayNextTry();
				}
				catch (...)
				{
				}

				lock.lock();

				mProcessingTextureDataQ.erase(textureData);
			}

			textureData.reset();   // for the tests: an empty queue means that no thread keeps a picture
			lock.unlock();
		}
	}
}

std::atomic<bool> TextureLoader::paused = false;

void TextureLoader::load(std::shared_ptr<TextureData> textureData)   // NOLINT
{
	std::unique_lock<std::mutex> lock(mLoaderLock);

	// Make sure it's not already loaded, nor impossible to read
	if (textureData->isLoaded() || textureData->isDelayed())
		return;

	// If is is currently loading, don't add again
	if (mProcessingTextureDataQ.find(textureData) != mProcessingTextureDataQ.cend())
		return;

	// Remove it from the queue if it is already there
	if (mTextureDataQSet.erase(textureData) > 0)
	{
		auto tx = std::find(mTextureDataQ.cbegin(), mTextureDataQ.cend(), textureData);
		if (tx != mTextureDataQ.cend())
			mTextureDataQ.erase(tx);
	}

	// Put it on the start of the queue as we want the newly requested textures to load first
	mTextureDataQ.push_front(textureData);
	mTextureDataQSet.insert(textureData);

	mEvent.notify_one();
}

bool TextureLoader::remove(std::shared_ptr<TextureData> textureData)   // NOLINT
{
	// Just remove it from the queue so we don't attempt to load it
	std::unique_lock<std::mutex> lock(mLoaderLock);

	if (mTextureDataQSet.erase(textureData) > 0)
	{
		auto tx = std::find(mTextureDataQ.cbegin(), mTextureDataQ.cend(), textureData);
		if (tx != mTextureDataQ.cend())
			mTextureDataQ.erase(tx);

		return true;
	}

	return false;
}

void TextureLoader::clearQueue()
{
	std::unique_lock<std::mutex> lock(mLoaderLock);

	// Just abort any waiting texture
	mTextureDataQSet.clear();
	mTextureDataQ.clear();
}

int TextureLoader::getQueueSize()
{
	std::unique_lock<std::mutex> lock(mLoaderLock);
	return mTextureDataQSet.size() + mProcessingTextureDataQ.size();
}
void TextureResource::updateFromExternalPixels(unsigned char* dataRGBA, size_t width, size_t height)
{
	// This is only valid if we have a local texture data object
	if (mTextureData == nullptr)
		return;

	mTextureData->updateFromExternalRGBA(dataRGBA, width, height);
}

void TextureResource::initFromMemory(const char* data, size_t length)
{
	// This is only valid if we have a local texture data object
	if (mTextureData == nullptr)
		return;

	mTextureData->releaseVRAM();
	mTextureData->releaseRAM();
	mTextureData->initImageFromMemory((const unsigned char*)data, length);
}

bool TextureResource::isTiled() const
{
	auto data = mTextureData ? mTextureData : sTextureDataManager->get(this, TextureLoadMode::NOLOAD);
	return data ? data->tiled() : false;
}

bool TextureResource::isScalable() const
{
	auto data = mTextureData ? mTextureData : sTextureDataManager->get(this, TextureLoadMode::NOLOAD);
	return data ? data->isScalable() : false;
}

void TextureResource::setRequired(bool value) const
{
	if (mTextureData != nullptr)
		return;

	auto data = sTextureDataManager->get(this, TextureLoadMode::NOLOAD);
	if (data != nullptr)
		data->setRequired(value);
}

bool TextureResource::bind()
{
	if (mTextureData != nullptr)
	{
		mTextureData->uploadAndBind();
		return true;
	}

	return sTextureDataManager->bind(this);
}

void TextureResource::cancelAsync(std::shared_ptr<TextureResource> texture)
{
	if (texture != nullptr)
		sTextureDataManager->cancelAsync(texture.get());
}

// For scalable source images in textures we want to set the resolution to rasterize at
void TextureResource::rasterizeAt(size_t width, size_t height)
{
	// The sizes are unsigned: a negative theme size is mirrored by Math::rasterSize() before the
	// conversion, where a direct cast of a negative float would be undefined.
	auto data = mTextureData ? mTextureData : sTextureDataManager->get(this, TextureLoadMode::NOLOAD);
	if (data != nullptr)
		data->rasterizeAt((float)width, (float)height);
}

bool TextureResource::isLoaded() const
{
	if (mTextureData != nullptr)
		return mTextureData->isLoaded();

	auto data = sTextureDataManager->get(this, TextureLoadMode::NOLOAD);
	if (data != nullptr)
		return data->isLoaded();

	return true;
}

size_t TextureResource::getTotalMemoryUsage(MemoryUsageType type)
{
	size_t total = 0;

	// Count up all textures that manage their own texture data
	for (auto tex : sNonDynamicTextureResources)
		total += tex->mTextureData->getMemoryUsage(type);

	// Now get the committed memory from the manager
	total += sTextureDataManager->getTotalMemoryUsage(type);

	return total;
}

size_t TextureResource::getMemoryUsage(MemoryUsageType type)
{
	auto data = mTextureData ? mTextureData : sTextureDataManager->get(this, TextureLoadMode::NOLOAD);
	return data != nullptr ? data->getMemoryUsage(type) : 0;
}

bool TextureResource::unload()
{
	// TextureData waits for a decode in progress, under its own load lock
	auto data = mTextureData ? mTextureData : sTextureDataManager->get(this, TextureLoadMode::NOLOAD);
	return data && data->unload();
}

void TextureResource::reload(TextureLoadMode mode)
{
	// For dynamically loaded textures the texture manager will load them on demand.
	// For manually loaded textures we have to reload them here
	if (mTextureData)
	{
		if (!mTextureData->isLoaded())
			mTextureData->load();
	}
	else
		sTextureDataManager->get(this, mode);
}

void TextureResource::clearQueue()
{
	sTextureDataManager->clearQueue();
}

int TextureResource::getQueueSize()
{
	return sTextureDataManager->getQueueSize();
}

const Vector2i TextureResource::getSize() const
{
	auto data = mTextureData ? mTextureData : sTextureDataManager->get(this, TextureLoadMode::NOLOAD);
	return data && data->isLoaded() ? data->getSize() : Vector2i::Zero();   //	mSize;
}

const Vector2f TextureResource::getPhysicalSize() const
{
	auto data = mTextureData ? mTextureData : sTextureDataManager->get(this, TextureLoadMode::NOLOAD);
	return data && data->isLoaded() ? data->getPhysicalSize() : Vector2f::Zero();   // mPhysicalSize;
}

void TextureResource::cleanupVRAM()
{
	sTextureDataManager->cleanupVRAM();
}
// Shared texture cache: sTextureMap keeps weak references so an unused texture
// can disappear, while sNonDynamicTextureResources tracks images that own their
// data and must be counted in memory usage. get() revives a cached entry,
// updates its VRAM budget when needed, or creates a new resource. Cache keys
// include tiling, filtering and share id so different views do not collide.
std::unique_ptr<TextureDataManager> TextureResource::sTextureDataManager;
std::map<TextureResource::TextureKeyType, std::weak_ptr<TextureResource>> TextureResource::sTextureMap;
std::set<TextureResource*> TextureResource::sNonDynamicTextureResources;

TextureResource::TextureResource(const std::string& path, bool tile, bool linear, bool dynamic, bool allowAsync, const MaxSizeInfo* maxSize)
    : mTextureData(nullptr), mForceLoad(false)
{
	// Create a texture data object for this texture
	if (!path.empty())
	{
		// If there is a path then the 'dynamic' flag tells us whether to use the texture
		// data manager to manage loading/unloading of this texture
		if (dynamic)
		{
			std::shared_ptr<TextureData> data = sTextureDataManager->add(this, tile, linear);
			if (maxSize != nullptr)
				data->setMaxSize(*maxSize);

			data->initFromPath(path);

			if (allowAsync && Settings::getInstance()->getBool("AsyncImages"))   // && ImageIO::loadImageSize(ResourceManager::getInstance()->getResourcePath(path), &width, &height))
				data->setScalable(Utils::FileSystem::isSVG(path));
			else
				sTextureDataManager->load(data, true);   // Force the texture manager to load it using a blocking load
		}
		else
		{
			mTextureData = std::make_shared<TextureData>(tile, linear);

			if (maxSize != nullptr)
				mTextureData->setMaxSize(*maxSize);

			mTextureData->setDynamic(false);
			mTextureData->initFromPath(path);
			mTextureData->load();
		}
	}
	else
	{
		// Create a texture managed by this class because it cannot be dynamically loaded and unloaded
		mTextureData = std::make_shared<TextureData>(tile, linear);
		mTextureData->setDynamic(false);
	}

	if (mTextureData != nullptr && sNonDynamicTextureResources.find(this) == sNonDynamicTextureResources.end())
		sNonDynamicTextureResources.insert(this);
}

TextureResource::~TextureResource()
{
	LOG(LogDebug) << "~TextureResource";

	if (mTextureData == nullptr)
		sTextureDataManager->remove(this);
	else if (sNonDynamicTextureResources.size() > 0)
	{
		auto pthis = sNonDynamicTextureResources.find(this);
		if (pthis != sNonDynamicTextureResources.end())
			sNonDynamicTextureResources.erase(pthis);
	}
}

void TextureResource::cleanupTextureResourceCache()
{
	std::vector<TextureKeyType> toRemove;

	for (auto item : sTextureMap)   // NOLINT
		if (item.second.expired())
			toRemove.push_back(item.first);

	for (auto tmp : toRemove)   // NOLINT
		sTextureMap.erase(tmp);
}

std::shared_ptr<TextureResource> TextureResource::get(const std::string& path, bool tile, bool linear, bool forceLoad, bool dynamic, bool asReloadable, const MaxSizeInfo* maxSize, const std::string& shareId)
{
	std::shared_ptr<ResourceManager>& rm = ResourceManager::getInstance();

	const std::string canonicalPath = Utils::FileSystem::getCanonicalPath(path);
	if (canonicalPath.empty())
	{
		std::shared_ptr<TextureResource> tex = std::make_shared<TextureResource>("", tile, linear, false, false);
		rm->addReloadable(tex);   // make sure we get properly deinitialized even though we do nothing on reinitialization
		return tex;
	}

	// internal resources should not be dynamic
	if (canonicalPath.length() > 0 && canonicalPath[0] == ':')
		dynamic = false;

	TextureKeyType key(canonicalPath, tile, linear, shareId);

	// TextureKeyType key(canonicalPath, tile, linear);
	auto foundTexture = sTextureMap.find(key);
	if (foundTexture != sTextureMap.cend())
	{
		if (!foundTexture->second.expired())
		{
			std::shared_ptr<TextureResource> rc = foundTexture->second.lock();

			if (maxSize != nullptr && !maxSize->empty() && Settings::getInstance()->getBool("OptimizeVRAM"))
			{
				std::shared_ptr<TextureData> dt;
				if (rc->mTextureData != nullptr)
					dt = rc->mTextureData;
				else
					dt = sTextureDataManager->get(rc.get(), TextureLoadMode::NOLOAD);

				if (dt != nullptr)
				{
					dt->setMaxSize(*maxSize);

					if (dt->isLoaded() && !dt->isMaxSizeValid())
					{
						dt->releaseVRAM();
						dt->releaseRAM();
						dt->load();
					}
				}
			}

			return rc;
		}
		else if (!asReloadable)
			sTextureMap.erase(foundTexture);
	}

	// need to create it
	std::shared_ptr<TextureResource> tex;
	tex = std::make_shared<TextureResource>(std::get<0>(key), tile, linear, dynamic, !forceLoad, maxSize);

	auto loadMode = forceLoad ? TextureLoadMode::STANDARD : TextureLoadMode::NOLOAD;
	std::shared_ptr<TextureData> data = sTextureDataManager->get(tex.get(), loadMode);

	if (asReloadable)
	{
		sTextureMap[key] = std::weak_ptr<TextureResource>(tex);

		// Add it to the reloadable list
		rm->addReloadable(tex);
	}

	if (data != nullptr && maxSize != nullptr)
		data->setMaxSize(*maxSize);

	// Force load it if necessary. Note that it may get dumped from VRAM if we run low
	if (forceLoad)
	{
		tex->mForceLoad = forceLoad;

		if (data != nullptr && !data->isLoaded())
			data->load();
	}

	return tex;
}
}   // namespace OldStore
