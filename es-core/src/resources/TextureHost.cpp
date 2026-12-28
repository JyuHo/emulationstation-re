#include "resources/TextureHost.h"

#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "renderers/Renderer.h"
#include "resources/PdfHandler.h"
#include "resources/ResourceManager.h"
#include "utils/RustText.h"

using Utils::RustText::text;

IPdfHandler* IPdfHandler::instance = nullptr;

namespace
{
	void give(void* out, EsAppend append, const std::string& value)
	{
		const EsText view = Utils::RustText::view(value);
		append(out, view.data, view.length);
	}

	uint32_t create(const EsNewTexture* texture, const uint8_t* pixels) noexcept
	{
		const auto make = texture->hasSmallerCopies ? Renderer::createMipmappedTexture : Renderer::createTexture;
		return make(Renderer::Texture::RGBA, texture->isSmooth, texture->isRepeated, texture->size.width, texture->size.height, const_cast<uint8_t*>(pixels));
	}

	void update(uint32_t id, EsPixels size, const uint8_t* pixels) noexcept
	{
		Renderer::updateTexture(id, Renderer::Texture::RGBA, 0, 0, size.width, size.height, const_cast<uint8_t*>(pixels));
	}

	void bind(uint32_t id) noexcept
	{
		Renderer::bindTexture(id);
	}

	void destroy(uint32_t id) noexcept
	{
		Renderer::destroyTexture(id);
	}

	bool readsDocuments() noexcept
	{
		return IPdfHandler::instance != nullptr;
	}

	void documentPage(EsText document, int32_t page, int32_t dpi, void* out, EsAppend append) noexcept
	{
		give(out, append, IPdfHandler::instance->extractPdfPage(text(document), page, dpi));
	}

	EsPixels screen() noexcept
	{
		return { Renderer::getScreenWidth(), Renderer::getScreenHeight() };
	}

	bool savesMemory() noexcept
	{
		return Settings::getInstance()->getBool("OptimizeVRAM");
	}

	bool readsLater() noexcept
	{
		return Settings::getInstance()->getBool("AsyncImages");
	}

	size_t maxMemory() noexcept
	{
		return static_cast<size_t>(Settings::getInstance()->getInt("MaxVRAM")) * 1024 * 1024;
	}

	void home(void* out, EsAppend append) noexcept
	{
		give(out, append, Paths::getHomePath());
	}

	void cache(void* out, EsAppend append) noexcept
	{
		give(out, append, Paths::getCachePath());
	}

	void resourcePath(EsText path, void* out, EsAppend append) noexcept
	{
		give(out, append, ResourceManager::getInstance()->getResourcePath(text(path)));
	}

	void writeLog(EsTextureLevel level, EsText line) noexcept
	{
		LOG(level == EsTextureLevel::Error ? LogError : LogDebug) << text(line);
	}
}   // namespace

EsTextures* TextureHost::open()
{
	const EsTextureFunctions functions = { create, update, bind, destroy, decode, free, draw, readsDocuments, documentPage,
		saveVideoPicture, screen, savesMemory, readsLater, maxMemory, home, cache, resourcePath, writeLog };
	return es_textures_open(&functions);
}
