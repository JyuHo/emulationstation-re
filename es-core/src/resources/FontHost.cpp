#include "resources/FontHost.h"

#include "LocaleES.h"
#include "Log.h"
#include "Settings.h"
#include "components/RustCanvas.h"
#include "renderers/Renderer.h"
#include "resources/FontLibrary.h"
#include "resources/ResourceManager.h"
#include "resources/TextureResource.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

using Utils::RustText::text;

namespace
{
	using Picture = std::shared_ptr<TextureResource>;

	bool fromRight(EsText line, void* out, EsAppend append) noexcept
	{
		if (!EsLocale::isRTL())
			return false;

		const std::string ordered = FontLibrary::orderFromRight(text(line));
		append(out, Utils::RustText::view(ordered).data, ordered.length());
		return true;
	}

	void read(EsText path, void* out, EsAppend append) noexcept
	{
		const ResourceData file = ResourceManager::getInstance()->getFileData(text(path));
		if (file.ptr != nullptr)
			append(out, file.ptr.get(), file.length);
	}

	bool hasFile(EsText path) noexcept
	{
		return ResourceManager::getInstance()->fileExists(text(path));
	}

	void folders(void* out, EsAppend add) noexcept
	{
		for (const std::string& folder : ResourceManager::getInstance()->getResourcePaths())
			add(out, Utils::RustText::view(folder).data, folder.length());
	}

	void* openPicture(EsText path, float (*size)[2]) noexcept
	{
		const Picture picture = TextureResource::get(text(path), true, true, true, false, true);
		if (picture == nullptr)
			return nullptr;

		const Vector2f own = picture->getPhysicalSize();
		(*size)[0] = own.x();
		(*size)[1] = own.y();
		return new Picture(picture);
	}

	void freePicture(void* picture) noexcept
	{
		delete static_cast<Picture*>(picture);
	}

	int32_t screenWidth() noexcept
	{
		return Renderer::getScreenWidth();
	}

	bool isBetweenPixels() noexcept
	{
		return Settings::getInstance()->getBool("TextSubpixel");
	}

	void error(EsText line) noexcept
	{
		LOG(LogError) << text(line);
	}

	uint32_t create(int32_t side) noexcept
	{
		return Renderer::createTexture(Renderer::Texture::ALPHA, true, false, side, side, nullptr);
	}

	void update(uint32_t id, const int32_t (*place)[4], const uint8_t* pixels) noexcept
	{
		const auto& [x, y, width, height] = *place;
		Renderer::updateTexture(id, Renderer::Texture::ALPHA, x, y, width, height, const_cast<uint8_t*>(pixels));
	}

	void destroy(uint32_t id) noexcept
	{
		Renderer::destroyTexture(id);
	}

	void bind(uint32_t id) noexcept
	{
		Renderer::bindTexture(id);
	}

	void setMatrix(const float (*matrix)[16]) noexcept
	{
		Renderer::setMatrix(rustTransform(*matrix));
	}

	Renderer::ShaderInfo outline(const EsFontLook& look)
	{
		const std::string color = Utils::String::toHexString(look.outlineColor);
		Renderer::ShaderInfo shader;
		shader.path = ":/shaders/text-outline.glsl";
		shader.parameters["outlineSize"] = std::to_string(look.outline);
		shader.parameters["outlineColor"] = color;
		shader.parameters["shadowColor"] = color;
		shader.parameters["shadowOffset"] = "0 0";
		return shader;
	}

	void draw(EsVertex* letters, size_t count, const EsFontLook* look, bool isChanged) noexcept
	{
		auto* vertices = reinterpret_cast<Renderer::Vertex*>(letters);
		Renderer::ShaderInfo around;
		if (look->outline >= 0)
			around = outline(*look);

		const void* shader = look->outline >= 0 ? &around : look->shader;
		vertices->customShader = static_cast<Renderer::ShaderInfo*>(const_cast<void*>(shader));
		Renderer::drawTriangleStrips(vertices, static_cast<unsigned int>(count), Renderer::Blend::SRC_ALPHA, Renderer::Blend::ONE_MINUS_SRC_ALPHA, isChanged);
		vertices->customShader = nullptr;
	}

	void drawPicture(void* picture, EsVertex (*corners)[4]) noexcept
	{
		if (!(*static_cast<Picture*>(picture))->bind())
			return;

		const auto* vertices = reinterpret_cast<const Renderer::Vertex*>(*corners);
		if (Settings::DebugImage())
		{
			const Vector2f place = vertices[0].pos;
			const float side = vertices[3].pos.x() - place.x();
			Renderer::drawRect(place.x(), place.y(), side, side, 0xFF000033, 0xFF000033);
		}
		Renderer::drawTriangleStrips(vertices, 4);
	}
}   // namespace

EsFonts* FontHost::fonts()
{
	static EsFonts* opened = []
	{
		EsFontFunctions functions = { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, fromRight, read, hasFile, folders, openPicture, freePicture, screenWidth, isBetweenPixels, error, create, update, destroy, bind, setMatrix, draw, drawPicture };
		FontLibrary::addTo(functions);
		return es_fonts_open(&functions);
	}();
	return opened;
}
