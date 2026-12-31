#include "resources/Font.h"

#include "renderers/Renderer.h"
#include "resources/FontHost.h"
#include "es_rust_core_socle.h"
#include "utils/RustText.h"

std::shared_ptr<Font> Font::getFromTheme(const ThemeData::ThemeElement* elem, unsigned int properties, const std::shared_ptr<Font>& orig, bool menu)
{
	using namespace ThemeFlags;
	if (!(properties & (FONT_PATH | FONT_SIZE)))
		return orig;

	const bool hasSize = (properties & FONT_SIZE) && elem->has("fontSize");
	const bool hasPath = (properties & FONT_PATH) && elem->has("fontPath");
	int32_t size = 0;
	std::string path;
	es_core_theme_font(orig != nullptr, orig ? orig->mSize : 0, orig ? Utils::RustText::view(orig->mPath) : EsText{}, properties, hasSize,
	    hasSize ? elem->get<float>("fontSize") : 0.0f, hasPath, Utils::RustText::view(hasPath ? elem->get<std::string>("fontPath") : std::string()),
	    Utils::RustText::view(getDefaultPath()), Renderer::getScreenWidth(), Renderer::getScreenHeight(), &size, &path, Utils::RustText::append);
	return get(size, path, menu);
}

void Font::OnThemeChanged()
{
	es_fonts_find_pictures(FontHost::fonts());
}
