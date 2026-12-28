#pragma once
// What OldStore.h asks of ES, and the rules that were already in Rust, from the C++ code before it.

#include "OldTextureMemory.h"
#include "OldTextures.h"
#include "../texture_world.h"

#include "es_rust_textures.h"
#include "utils/RustText.h"

#include <nanosvg/nanosvg.h>
#include <nanosvg/nanosvgrast.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <list>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <tuple>
#include <unordered_map>

#undef LOG
#define LOG(level) if (true) {} else std::cerr

namespace OldStore
{
	namespace Renderer
	{
		using namespace TextureWorld;
		namespace Texture
		{
			enum Type { RGBA };
		}
		inline int getScreenWidth() { return world.screen.width; }
		inline int getScreenHeight() { return world.screen.height; }
		inline void bindTexture(unsigned int id) { oldCard.bind(id); }
		inline void destroyTexture(unsigned int id) { oldCard.destroy(id); }
		inline unsigned int createTexture(Texture::Type, bool linear, bool repeat, unsigned int width, unsigned int height, void* data)
		{
			return oldCard.create({ { (int)width, (int)height }, linear, repeat, false }, static_cast<uint8_t*>(data));
		}
		inline unsigned int createMipmappedTexture(Texture::Type, bool linear, bool repeat, unsigned int width, unsigned int height, void* data)
		{
			return oldCard.create({ { (int)width, (int)height }, linear, repeat, true }, static_cast<uint8_t*>(data));
		}
		inline void updateTexture(unsigned int id, Texture::Type, unsigned int, unsigned int, unsigned int width, unsigned int height, void* data)
		{
			oldCard.update(id, { (int)width, (int)height }, static_cast<uint8_t*>(data));
		}
	}

	namespace Paths
	{
		inline std::string getHomePath() { return TextureWorld::home; }
		inline std::string getCachePath() { return TextureWorld::home + "/old"; }
	}

	struct Settings
	{
		static Settings* getInstance()
		{
			static Settings settings;
			return &settings;
		}
		bool getBool(const std::string& name) const { return name == "AsyncImages" ? TextureWorld::world.isAsync : TextureWorld::world.savesMemory; }
		int getInt(const std::string&) const { return TextureWorld::world.maxMemory; }
	};

	struct ImageIO
	{
		static unsigned char* loadFromMemoryRGBA32(const unsigned char* data, size_t size, size_t& width, size_t& height, MaxSizeInfo* maxSize, Vector2i* own, Vector2i* kept, int index)
		{
			unsigned char* pixels = TextureWorld::decode(TextureWorld::oldReads, data, size, width, height, maxSize, own, index);
			*kept = (int)width != own->x() || (int)height != own->y() ? Vector2i(width, height) : Vector2i(0, 0);
			return pixels;
		}
		static void flipPixelsVert(unsigned char* pixels, const size_t& width, const size_t& height) { OldPictures::flipPixelsVert(pixels, width, height); }
	};

	struct ResourceData
	{
		const std::shared_ptr<unsigned char> ptr;
		const size_t length;
	};
	struct IReloadable
	{
		virtual ~IReloadable() = default;
		virtual bool unload() = 0;
		virtual void reload() = 0;
	};
	struct ResourceManager
	{
		static std::shared_ptr<ResourceManager>& getInstance()
		{
			static auto resources = std::make_shared<ResourceManager>();
			return resources;
		}
		void addReloadable(const std::weak_ptr<IReloadable>&) {}
		ResourceData getFileData(const std::string& path) const
		{
			std::ifstream file(TextureWorld::resourcePath(path), std::ios::binary);
			const std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
			std::shared_ptr<unsigned char> data(new unsigned char[content.size() + 1], std::default_delete<unsigned char[]>());
			memcpy(data.get(), content.data(), content.size());
			return { data, content.size() };
		}
	};

	inline bool saveVideoPicture(const std::string& video, const std::string& to) { return TextureWorld::saveVideoPicture(TextureWorld::oldReads, video, to); }

	namespace Utils
	{
		namespace RustText = ::Utils::RustText;

		namespace String
		{
			inline std::string replace(const std::string& text, const std::string& what, const std::string& with)
			{
				std::string out;
				es_text_replace(RustText::view(text), RustText::view(what), RustText::view(with), &out, RustText::append);
				return out;
			}
		}

		namespace Time
		{
			struct DateTime
			{
				static DateTime now() { return {}; }
				double elapsedSecondsSince(const DateTime&) const { return 0; }
			};
		}

		namespace FileSystem
		{
			inline bool exists(const std::string& path) { return std::filesystem::exists(path); }
			inline bool removeFile(const std::string& path) { return std::filesystem::remove(path); }
			inline bool createDirectory(const std::string& path) { return std::filesystem::create_directories(path); }
			inline std::string getParent(const std::string& path) { return RustText::text(es_path_parent(RustText::view(path))); }
			inline Time::DateTime getFileCreationDate(const std::string&) { return {}; }
			inline bool isSVG(const std::string& path) { return es_path_media(RustText::view(path)) == ES_MEDIA_SVG; }
			inline std::string getCanonicalPath(const std::string& path)
			{
				if (path.size() >= 2 && path[0] == ':' && path[1] == '/')
					return path;
				std::string out;
				es_path_normalize(RustText::view(path), &out, RustText::append);
				return out;
			}
			inline std::string changeExtension(const std::string& path, const std::string& extension)
			{
				return path.substr(0, path.rfind('.')) + extension;
			}
			inline std::string createRelativePath(const std::string& path, const std::string& folder, bool)
			{
				std::string out;
				es_path_create_relative(RustText::view(path), RustText::view(folder), RustText::view(TextureWorld::home), &out, RustText::append);
				return out;
			}
			inline std::string resolveRelativePath(const std::string& path, const std::string& folder, bool)
			{
				std::string out;
				return es_path_resolve(RustText::view(path), RustText::view(folder), RustText::view(TextureWorld::home), &out, RustText::append) ? getCanonicalPath(out) : out;
			}
		}

		namespace Zip
		{
			typedef size_t (*zip_callback)(void* out, uint64_t place, const void* data, size_t size);
			struct ZipFile
			{
				TextureWorld::Archive files;
				bool load(const std::string& path)
				{
					const auto found = TextureWorld::archives.find(path);
					if (found != TextureWorld::archives.end())
						files = found->second;
					return found != TextureWorld::archives.end();
				}
				std::vector<std::string> namelist() const
				{
					std::vector<std::string> names;
					for (const auto& file : files)
						names.push_back(file.first);
					return names;
				}
				bool readBuffered(const std::string& name, zip_callback add, void* out) const
				{
					for (const auto& file : files)
					{
						if (file.first == name)
							return add(out, 0, file.second.data(), file.second.size()) == file.second.size();
					}
					return false;
				}
			};
		}
	}

	// The rules
	inline int es_comic_cover(const std::vector<std::string>& names)
	{
		const std::string cover = OldTextureMemory::cover(names);
		return cover.empty() ? -1 : (int)(std::find(names.begin(), names.end(), cover) - names.begin());
	}

	enum class EsTextureKind { Picture, Drawing, Comic, Document, Video };
	struct EsTextureSource
	{
		EsTextureKind kind;
		size_t length;
		int index;
	};
	inline EsTextureSource es_texture_source(EsText path)
	{
		static const std::map<std::string, EsTextureKind> KINDS = { { "picture", EsTextureKind::Picture }, { "svg", EsTextureKind::Drawing },
			{ "cbz", EsTextureKind::Comic }, { "pdf", EsTextureKind::Document }, { "video", EsTextureKind::Video } };
		const auto source = OldTextureMemory::source(::Utils::RustText::text(path));
		return { KINDS.at(source.kind), source.path.size(), source.subImageIndex };
	}

	inline bool es_texture_needs_smaller_copies(EsText path, EsPixels size, bool isKept)
	{
		OldTextureMemory::Texture texture{ ::Utils::RustText::text(path), size.width, size.height };
		texture.mReloadable = texture.mLinear = isKept;
		return texture.useMipmaps();
	}
	struct EsTextureMemory
	{
		EsPixels size;
		bool hasPixels, isOnCard, hasSmallerCopies, needsSmallerCopies;
	};
	inline size_t es_texture_memory(const EsTextureMemory& picture, uint8_t type)
	{
		OldTextureMemory::Texture texture{ "", picture.size.width, picture.size.height, picture.hasPixels, picture.isOnCard,
			picture.hasSmallerCopies || (picture.needsSmallerCopies && type == 3) };
		return texture.getMemoryUsage(static_cast<OldTextureMemory::MemoryUsageType>(type));
	}
	struct EsSizes
	{
		const size_t* items;
		size_t count;
	};
	inline void es_textures_to_release(EsSizes sizes, size_t size, size_t max, void* out, void (*add)(void*, size_t))
	{
		if (size < max)
			return;
		for (size_t i = sizes.count; i-- > 0;)
		{
			if (sizes.items[i] == 0)
				continue;
			add(out, i);
			size -= sizes.items[i];
			if (size <= max)
				break;
		}
	}

	// A picture with these sizes
	inline OldTexture rules(EsPixels size, EsArea own, const EsPictureLimit& limit)
	{
		OldTexture texture;
		texture.mSize = Vector2i(size.width, size.height);
		texture.mPhysicalSize = Vector2f(own.width, own.height);
		texture.mMaxSize = MaxSizeInfo(limit.width, limit.height, limit.covers);
		texture.screen = Vector2i(TextureWorld::world.screen.width, TextureWorld::world.screen.height);
		return texture;
	}
	inline EsPictureLimit limitOfRules(const OldTexture& texture) { return { texture.mMaxSize.x(), texture.mMaxSize.y(), texture.mMaxSize.externalZoom() }; }

	inline bool es_texture_takes_limit(EsArea own, EsPictureLimit limit, EsPictureLimit asked)
	{
		OldTexture texture = rules({}, own, limit);
		texture.setMaxSize(MaxSizeInfo(asked.width, asked.height, asked.covers));
		const EsPictureLimit now = limitOfRules(texture);
		return now.width == asked.width && now.height == asked.height && now.covers == asked.covers;
	}
	inline bool es_texture_has_enough_pixels(EsPixels size, EsArea own, EsPictureLimit limit) { return rules(size, own, limit).isMaxSizeValid(); }
	inline bool es_texture_uses_limit(EsPictureLimit limit, EsPixels) { return rules({}, {}, limit).usesLimit(); }
	inline bool es_texture_grow_drawing(EsArea size, EsArea asked, EsArea* next)
	{
		OldTexture texture = rules({}, size, {});
		texture.mScalable = texture.loaded = true;
		texture.mScalableMinimumSize = Vector2f(next->width, next->height);
		const bool grows = texture.rasterizeAt(asked.width, asked.height);
		*next = { texture.mScalableMinimumSize.x(), texture.mScalableMinimumSize.y() };
		return grows;
	}
	inline bool es_texture_grow_picture(EsPixels size, EsArea own, EsArea asked, EsPixels, EsPictureLimit* limit)
	{
		OldTexture texture = rules(size, own, *limit);
		const bool grows = texture.rasterizeAt(asked.width, asked.height);
		*limit = limitOfRules(texture);
		return grows;
	}

	inline MaxSizeInfo limitOrEmpty(const EsPictureLimit* limit) { return limit != nullptr ? MaxSizeInfo(limit->width, limit->height, limit->covers) : MaxSizeInfo::Empty; }
	inline EsArea es_drawing_size(EsArea own, const EsArea* asked, const EsPictureLimit* limit)
	{
		const Vector2f size = OldPictures::svgSourceSize(own.width, own.height, asked != nullptr ? Vector2f(asked->width, asked->height) : Vector2f(0, 0), limitOrEmpty(limit));
		return { size.x(), size.y() };
	}
	inline EsPixels es_drawing_pixels(EsArea own, EsArea size, const EsPictureLimit* limit, EsPixels screen)
	{
		const Vector2i pixels = OldPictures::svgRasterSize(own.width, own.height, Vector2f(size.width, size.height), limitOrEmpty(limit), Vector2i(screen.width, screen.height));
		return { pixels.x(), pixels.y() };
	}
}   // namespace OldStore
