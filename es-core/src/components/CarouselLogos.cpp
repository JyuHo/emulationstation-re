// Carousel logo loading.
//
// Logos are cached per entry and loaded lazily when they enter the visible
// window. ensureLogo() resolves the image or text logo according to the
// configured image source and falls back to a text logo when the artwork is
// missing.
#include "CarouselComponent.h"
#include "Settings.h"
#include "Log.h"
#include "animations/LambdaAnimation.h"
#include "Sound.h"
#include "LocaleES.h"
#include "InputManager.h"
#include "Window.h"
#include "Log.h"
#include "BindingManager.h"
#include "utils/RustText.h"
#include "es_rust_carousel_component.h"

void CarouselComponent::ensureLogos()
{
	std::vector<int32_t> items;
	updateItems();
	es_carousel_prepared(state(), &items, [](void* out, int32_t item)
	    { static_cast<std::vector<int32_t>*>(out)->push_back(item); });

	for (const int32_t item : items)
		ensureLogo(mEntries.at(item));
}

//  Render system carousel
void CarouselComponent::ensureLogo(IList<CarouselComponentData, IBindable*>::Entry& entry)
{
	if (entry.data.logo != nullptr)
		return;

	// itemTemplate
	const ThemeData::ThemeElement* carouselElem = mTheme->getElement(mThemeViewName, mThemeElementName, mThemeClass);
	if (carouselElem)
	{
		auto itemTemplate = std::find_if(carouselElem->children.cbegin(), carouselElem->children.cend(), [](const std::pair<std::string, ThemeData::ThemeElement>& ss)
		    { return ss.first == "itemTemplate"; });
		if (itemTemplate != carouselElem->children.cend())
		{
			CarouselItemTemplate* templ = new CarouselItemTemplate(entry.name, mWindow);
			templ->setScaleOrigin(0.0f);
			templ->setSize(getLogoSize() * mOptions->scale);
			templ->loadTemplatedChildren(&itemTemplate->second);

			entry.data.logo = std::shared_ptr<GuiComponent>(templ);
		}
	}

	if (!entry.data.logo)
	{
		const uint8_t source = static_cast<uint8_t>(mImageSource);
		const std::string mediaName = Utils::RustText::text(es_carousel_media_name(source));

		std::string marqueePath = entry.object->getProperty(mediaName).toString();
		const bool hasPath = !marqueePath.empty();
		const bool marqueeExists = hasPath && source != static_cast<uint8_t>(CarouselImageSource::TEXT) && Utils::FileSystem::exists(marqueePath);

		if (es_carousel_logo_as_image(source, hasPath, marqueeExists))
		{
			ImageComponent* logo = new ImageComponent(mWindow, false, true);
			logo->setMaxSize(getLogoSize() * mOptions->scale);

			if (es_carousel_component_logo_is_linear(source))   // If it's of type image, it's probably the systemview
				logo->setIsLinear(true);

			logo->applyTheme(mTheme, mThemeViewName, mThemeLogoName, ThemeFlags::COLOR | ThemeFlags::ALIGNMENT | ThemeFlags::VISIBLE);   //  ThemeFlags::PATH |
			logo->setImage(marqueePath, false, MaxSizeInfo(getLogoSize() * mOptions->scale), false);

			const float size[2] = { mSize.x(), mSize.y() };
			const float logoSize[2] = { mOptions->logo[0], mOptions->logo[1] };
			if (es_carousel_logo_rotates_by_target(source, size, logoSize))
				logo->setRotateByTargetSize(true);

			entry.data.logo = std::shared_ptr<GuiComponent>(logo);
		}
		else   // no logo in theme; use text
		{
			TextComponent* text = new TextComponent(mWindow, entry.name, Renderer::isSmallScreen() ? Font::get(FONT_SIZE_MEDIUM) : Font::get(FONT_SIZE_LARGE), 0x000000FF, ALIGN_CENTER);
			text->setScaleOrigin(0.0f);
			text->setSize(getLogoSize() * mOptions->scale);
			text->applyTheme(mTheme, mThemeViewName, mThemeLogoTextName, ThemeFlags::FONT_PATH | ThemeFlags::FONT_SIZE | ThemeFlags::COLOR | ThemeFlags::FORCE_UPPERCASE | ThemeFlags::LINE_SPACING | ThemeFlags::TEXT);

			uint8_t textAlignment[2];
			es_carousel_component_text_alignment(isVertical(), static_cast<uint8_t>(mLogoAlignment), textAlignment);
			text->setHorizontalAlignment(static_cast<Alignment>(textAlignment[0]));
			text->setVerticalAlignment(static_cast<Alignment>(textAlignment[1]));

			entry.data.logo = std::shared_ptr<GuiComponent>(text);
		}
	}

	entry.data.logo->updateBindings(entry.object);

	float origin[2];
	es_carousel_logo_origin(isVertical(), static_cast<uint8_t>(mLogoAlignment), origin);
	entry.data.logo->setOrigin(origin[0], origin[1]);

	const float logoSize[2] = { mOptions->logo[0], mOptions->logo[1] };
	float position[2];
	es_carousel_logo_position(logoSize, origin, position);
	entry.data.logo->setPosition(position[0], position[1], 0.0);

	auto storyboardExists = [](void* context, EsText name, EsText property)
	{
		return static_cast<GuiComponent*>(context)->storyBoardExists(Utils::RustText::text(name), Utils::RustText::text(property));
	};
	GuiComponent* logoContext = entry.data.logo.get();
	mAnyLogoHasScaleStoryboard = es_carousel_component_logo_has_storyboard_property(logoContext, Utils::RustText::view("scale"), storyboardExists);
	mAnyLogoHasOpacityStoryboard = es_carousel_component_logo_has_storyboard_property(logoContext, Utils::RustText::view("opacity"), storyboardExists);

	if (!entry.data.logo->selectStoryboard("deactivate") && !entry.data.logo->selectStoryboard())
		entry.data.logo->deselectStoryboard();
}
