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

// buffer values for scrolling velocity (left, stopped, right)
const int logoBuffersLeft[] = { -5, -2, -1 };
const int logoBuffersRight[] = { 1, 2, 5 };

void CarouselComponent::ensureLogos()
{
	if (mEntries.size() == 0)
		return;

	int center = mCursor;
	int logoCount = Math::min(mMaxLogoCount, (int)mEntries.size());
	int bufferLeft = logoBuffersLeft[0];
	int bufferRight = logoBuffersRight[0];

	if (logoCount == 1)
	{
		bufferLeft = 0;
		bufferRight = 0;
	}

	for (int i = center - logoCount / 2 + bufferLeft; i <= center + logoCount / 2 + bufferRight; i++)
	{
		int index = i % (int)mEntries.size();
		if (index < 0)
			index += (int)mEntries.size();

		ensureLogo(mEntries.at(index));
	}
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
			templ->setSize(mLogoSize * mLogoScale);
			templ->loadTemplatedChildren(&itemTemplate->second);

			entry.data.logo = std::shared_ptr<GuiComponent>(templ);
		}
	}

	if (!entry.data.logo)
	{
		std::string mediaName = "marquee";

		switch (mImageSource)
		{
		case CarouselImageSource::IMAGE:
			mediaName = "image";
			break;
		case CarouselImageSource::THUMBNAIL:
			mediaName = "thumbnail";
			break;
		case CarouselImageSource::TITLESHOT:
			mediaName = "titleshot";
			break;
		case CarouselImageSource::BOXART:
			mediaName = "boxart";
			break;
		case CarouselImageSource::BOXBACK:
			mediaName = "boxback";
			break;
		case CarouselImageSource::MARQUEE:
			mediaName = "marquee";
			break;
		case CarouselImageSource::FANART:
			mediaName = "fanart";
			break;
		case CarouselImageSource::CARTRIDGE:
			mediaName = "cartridge";
			break;
		case CarouselImageSource::MIX:
			mediaName = "mix";
			break;
		default:
			break;
		}

		std::string marqueePath = entry.object->getProperty(mediaName).toString();

		if (mImageSource != CarouselImageSource::TEXT && !marqueePath.empty() && Utils::FileSystem::exists(marqueePath))
		{
			ImageComponent* logo = new ImageComponent(mWindow, false, true);
			logo->setMaxSize(mLogoSize * mLogoScale);

			if (mImageSource == CarouselImageSource::IMAGE)   // If it's of type image, it's probably the systemview
				logo->setIsLinear(true);

			logo->applyTheme(mTheme, mThemeViewName, mThemeLogoName, ThemeFlags::COLOR | ThemeFlags::ALIGNMENT | ThemeFlags::VISIBLE);   //  ThemeFlags::PATH |
			logo->setImage(marqueePath, false, MaxSizeInfo(mLogoSize * mLogoScale), false);

			if (mImageSource == CarouselImageSource::IMAGE && mSize.x() != mLogoSize.x() && mSize.y() != mLogoSize.y())
				logo->setRotateByTargetSize(true);

			entry.data.logo = std::shared_ptr<GuiComponent>(logo);
		}
		else   // no logo in theme; use text
		{
			TextComponent* text = new TextComponent(mWindow, entry.name, Renderer::isSmallScreen() ? Font::get(FONT_SIZE_MEDIUM) : Font::get(FONT_SIZE_LARGE), 0x000000FF, ALIGN_CENTER);
			text->setScaleOrigin(0.0f);
			text->setSize(mLogoSize * mLogoScale);
			text->applyTheme(mTheme, mThemeViewName, mThemeLogoTextName, ThemeFlags::FONT_PATH | ThemeFlags::FONT_SIZE | ThemeFlags::COLOR | ThemeFlags::FORCE_UPPERCASE | ThemeFlags::LINE_SPACING | ThemeFlags::TEXT);

			if (mType == CarouselType::VERTICAL || mType == CarouselType::VERTICAL_WHEEL)
			{
				text->setHorizontalAlignment(mLogoAlignment);
				text->setVerticalAlignment(ALIGN_CENTER);
			}
			else
			{
				text->setHorizontalAlignment(ALIGN_CENTER);
				text->setVerticalAlignment(mLogoAlignment);
			}

			entry.data.logo = std::shared_ptr<GuiComponent>(text);
		}
	}

	entry.data.logo->updateBindings(entry.object);

	if (mType == CarouselType::VERTICAL || mType == CarouselType::VERTICAL_WHEEL)
	{
		if (mLogoAlignment == ALIGN_LEFT)
			entry.data.logo->setOrigin(0, 0.5);
		else if (mLogoAlignment == ALIGN_RIGHT)
			entry.data.logo->setOrigin(1.0, 0.5);
		else
			entry.data.logo->setOrigin(0.5, 0.5);
	}
	else
	{
		if (mLogoAlignment == ALIGN_TOP)
			entry.data.logo->setOrigin(0.5, 0);
		else if (mLogoAlignment == ALIGN_BOTTOM)
			entry.data.logo->setOrigin(0.5, 1);
		else
			entry.data.logo->setOrigin(0.5, 0.5);
	}

	Vector2f denormalized = mLogoSize * entry.data.logo->getOrigin();
	entry.data.logo->setPosition(denormalized.x(), denormalized.y(), 0.0);

	mAnyLogoHasScaleStoryboard = entry.data.logo->storyBoardExists("deactivate", "scale") ||
	    entry.data.logo->storyBoardExists("activate", "scale") ||
	    entry.data.logo->storyBoardExists("scroll", "scale") ||
	    entry.data.logo->storyBoardExists("", "scale");

	mAnyLogoHasOpacityStoryboard =
	    entry.data.logo->storyBoardExists("deactivate", "opacity") ||
	    entry.data.logo->storyBoardExists("activate", "opacity") ||
	    entry.data.logo->storyBoardExists("scroll", "opacity") ||
	    entry.data.logo->storyBoardExists("", "opacity");

	if (!entry.data.logo->selectStoryboard("deactivate") && !entry.data.logo->selectStoryboard())
		entry.data.logo->deselectStoryboard();
}
