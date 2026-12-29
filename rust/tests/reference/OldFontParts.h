#pragma once
// What OldFont.h asks of ES, see font_world.h.

#include "font_world.h"
#include "math/Misc.h"
#include "math/Transform4x4f.h"
#include "math/Vector2f.h"
#include "math/Vector2i.h"
#include "utils/StringUtil.h"

#include <ft2build.h>
#include FT_FREETYPE_H

#ifdef HAVE_FRIBIDI
#include <fribidi.h>
#endif

#ifdef HAVE_HARFBUZZ
#include <hb-ft.h>
#include <hb.h>
#endif

#include <memory>
#include <unordered_map>

#define LOG(level) OldFont::Quiet()

namespace OldFont
{
	struct Quiet
	{
		template <typename T>
		Quiet& operator<<(const T& /*value*/)
		{
			return *this;
		}
	};

	struct ByAge
	{
		template <typename T>
		bool operator()(const T* a, const T* b) const
		{
			return a->age < b->age;
		}
	};

	struct ResourceData
	{
		const std::shared_ptr<unsigned char> ptr;
		const size_t length;
	};

	struct ResourceManager
	{
		static ResourceManager* getInstance()
		{
			static ResourceManager manager;
			return &manager;
		}
		static bool fileExists(const std::string& path) { return FontWorld::hasFile(path); }
		static std::vector<std::string> getResourcePaths() { return FontWorld::folders(); }
		static ResourceData getFileData(const std::string& path)
		{
			const std::string& file = FontWorld::file(path);
			if (file.empty())
				return { nullptr, 0 };
			std::shared_ptr<unsigned char> data(new unsigned char[file.size()], std::default_delete<unsigned char[]>());
			memcpy(data.get(), file.data(), file.size());
			return { data, file.size() };
		}
		template <typename T>
		static void addReloadable(const T& /*font*/)
		{
		}
	};

	struct EsLocale
	{
		static bool isRTL() { return FontWorld::settings.isFromRight; }
	};

	struct Settings
	{
		static Settings* getInstance()
		{
			static Settings settings;
			return &settings;
		}
		static bool getBool(const std::string& /*name*/) { return FontWorld::settings.isBetweenPixels; }
		static bool DebugImage() { return false; }
	};

	class TextureResource
	{
	public:
		static std::shared_ptr<TextureResource> get(const std::string& path, bool, bool, bool, bool, bool)
		{
			return FontWorld::isPicture(path) ? std::make_shared<TextureResource>(path) : nullptr;
		}
		explicit TextureResource(const std::string& path) : mPath(path) {}
		Vector2f getPhysicalSize() const
		{
			const auto [width, height] = FontWorld::pictureSize(mPath);
			return Vector2f(width, height);
		}
		bool bind() const
		{
			FontWorld::card->journal.push_back("picture " + mPath);
			return FontWorld::isRead(mPath);
		}

	private:
		std::string mPath;
	};

	namespace ImageIO
	{
		inline Vector2i adjustPictureSize(Vector2i imageSize, Vector2i maxSize)
		{
			const EsPixels size = es_picture_fit_pixels({ imageSize.x(), imageSize.y() }, { maxSize.x(), maxSize.y() }, false);
			return Vector2i(size.width, size.height);
		}
	}   // namespace ImageIO

	namespace Utils
	{
		namespace String = ::Utils::String;

		namespace FileSystem
		{
			struct FileInfo
			{
				std::string path;
				bool hidden;
				bool directory;
			};

			inline std::string combine(const std::string& folder, const std::string& name) { return folder + "/" + name; }
			inline std::string getCanonicalPath(const std::string& path) { return path; }
			inline std::string getFileName(const std::string& path) { return path; }
			inline std::string getStem(const std::string& path) { return std::filesystem::path(path).stem().string(); }
			inline std::string getExtension(const std::string& path) { return std::filesystem::path(path).extension().string(); }
			inline std::vector<FileInfo> getDirectoryFiles(const std::string& folder)
			{
				std::vector<FileInfo> files;
				std::error_code error;
				for (const auto& entry : std::filesystem::directory_iterator(folder, error))
					files.push_back({ entry.path().string(), entry.path().filename().string()[0] == '.', entry.is_directory() });
				return files;
			}
		}   // namespace FileSystem
	}   // namespace Utils

	namespace Renderer
	{
		struct ShaderInfo
		{
			std::string path;
			std::map<std::string, std::string> parameters;
		};

		struct Vertex
		{
			Vector2f pos;
			Vector2f tex;
			unsigned int col = 0;
			float saturation = 1.0f;
			float cornerRadius = 0.0f;
			ShaderInfo* customShader = nullptr;

			Vertex() = default;
			Vertex(const Vector2f& place, const Vector2f& inTexture, unsigned int color) : pos(place), tex(inTexture), col(color) {}
		};
		static_assert(sizeof(Vertex) == sizeof(EsVertex));

		struct Rect
		{
			int x, y, w, h;
			Rect(int left, int top, int width, int height) : x(left), y(top), w(width), h(height) {}
		};

		namespace Texture
		{
			enum Type
			{
				ALPHA
			};
		}
		namespace Blend
		{
			enum Factor
			{
				SRC_ALPHA,
				ONE_MINUS_SRC_ALPHA
			};
		}
		namespace ScreenSettings
		{
			inline float fontScale() { return 1.0f; }
			inline float menuFontScale() { return 1.0f; }
		}   // namespace ScreenSettings

		inline int getScreenWidth() { return FontWorld::settings.screenWidth; }
		inline unsigned int convertColor(unsigned int color) { return __builtin_bswap32(color); }
		inline unsigned int mixColors(unsigned int first, unsigned int second, float part) { return es_color_mix(first, second, part); }

		inline unsigned int createTexture(Texture::Type, bool, bool, unsigned int width, unsigned int, void*) { return FontWorld::card->create(static_cast<int>(width)); }
		inline void destroyTexture(unsigned int id) { FontWorld::card->destroy(id); }
		inline void bindTexture(unsigned int id) { FontWorld::card->bind(id); }
		inline void setMatrix(const Transform4x4f& matrix) { FontWorld::card->setMatrix(reinterpret_cast<const float*>(&matrix)); }
		inline void updateTexture(unsigned int id, Texture::Type, int x, int y, int width, int height, const void* pixels)
		{
			FontWorld::card->update(id, x, y, width, height, static_cast<const uint8_t*>(pixels));
		}
		inline void drawRect(float, float, float, float, unsigned int, unsigned int) {}

		inline void drawTriangleStrips(const Vertex* vertices, size_t count, Blend::Factor = Blend::SRC_ALPHA, Blend::Factor = Blend::ONE_MINUS_SRC_ALPHA, bool isChanged = true)
		{
			std::string shader;
			if (vertices->customShader != nullptr)
			{
				shader = vertices->customShader->path;
				if (vertices->customShader->parameters.count("outlineSize") != 0)
					shader += " " + vertices->customShader->parameters["outlineSize"] + " " + vertices->customShader->parameters["outlineColor"];
			}
			const auto* corners = reinterpret_cast<const EsVertex*>(vertices);
			FontWorld::card->draw({ corners, corners + count }, shader, isChanged);
		}
	}   // namespace Renderer
}   // namespace OldFont
