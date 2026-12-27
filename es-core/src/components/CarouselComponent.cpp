// Carousel component.
//
// The carousel owns a list of IBindable entries, a logo texture per entry and
// the transition state used while scrolling. This file keeps the object
// lifecycle, entry management and visibility hooks; input handling, cursor
// animation, logo loading, theme parsing and rendering live in the companion
// Carousel*.cpp files.
//
// Entries are added by the owning view and are not owned by the carousel.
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

CarouselComponent::CarouselComponent(Window* window)
    : IList<CarouselComponentData, IBindable*>(window, ES_LIST_SLOW, ES_LIST_LOOP), mOptions(es_carousel_init(state()))
{
	mThemeViewName = "gamecarousel";
	mThemeLogoName = "gamecarouselLogo";
	mThemeLogoTextName = "gamecarouselLogoText";
	mThemeElementName = "gamecarousel";
	mThemeClass = "gamecarousel";

	// setThemedContext("logo", "logoText", "systemcarousel", "carousel") // For a future system view !?

	mWasRendered = false;
	mScreensaverActive = false;
	mDisable = false;
	mLastCursor = 0;
	mLastCursorState = CursorState::CURSOR_SCROLLING;

	setSize((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());

	mLogoAlignment = ALIGN_CENTER;
	mLogoRotationOrigin.x() = -5;
	mLogoRotationOrigin.y() = 0.5;
	mOptions->logo[0] = 0.25f * mSize.x();
	mOptions->logo[1] = 0.155f * mSize.y();
	mScrollSound = "";
	mDefaultTransition = "";
	mTransitionSpeed = 500;
	mImageSource = CarouselImageSource::THUMBNAIL;

	mAnyLogoHasScaleStoryboard = false;
	mAnyLogoHasOpacityStoryboard = false;
}

CarouselComponent::~CarouselComponent()
{
	clearEntries();
}

void CarouselComponent::clearEntries()
{
	mWasRendered = false;
	mLogoStoryboardsRunning = false;
	mEntries.clear();
}

void CarouselComponent::setDefaultBackground(unsigned int color, unsigned int colorEnd, bool gradientHorizontal)
{
	mOptions->color = color;
	mOptions->colorEnd = colorEnd;
	mOptions->isHorizontal = gradientHorizontal;
}

//  Render system carousel
void CarouselComponent::onShow()
{
	IList<CarouselComponentData, IBindable*>::onShow();

	if (!mWasRendered)
	{
		// If it's not rendered yet, every logo is null. Do defer storyboarding to the 1st render()
		return;
	}

	bool cursorStoryboardSet = false;

	for (int i = 0; i < (int)mEntries.size(); i++)
	{
		auto logo = mEntries.at(i).data.logo;
		if (logo)
			logo->isShowing() = true;
	}

	if (mCursor >= 0 && mCursor < (int)mEntries.size())
	{
		auto logo = mEntries.at(mCursor).data.logo;
		if (logo)
		{
			if (logo->selectStoryboard("activate"))
			{
				startLogoStoryboard(*logo);
				cursorStoryboardSet = true;
			}
			else if (logo->selectStoryboard())
			{
				startLogoStoryboard(*logo);
				cursorStoryboardSet = true;
			}
			else
				logo->deselectStoryboard();
		}
	}

	for (int i = 0; i < (int)mEntries.size(); i++)
	{
		if (cursorStoryboardSet && mCursor == i)
			continue;

		auto logo = mEntries.at(i).data.logo;
		if (logo && (logo->selectStoryboard("scroll") || logo->selectStoryboard()))
			startLogoStoryboard(*logo);
	}
}

void CarouselComponent::onHide()
{
	IList<CarouselComponentData, IBindable*>::onHide();

	for (int i = 0; i < (int)mEntries.size(); i++)
	{
		auto logo = mEntries.at(i).data.logo;
		if (logo)
			logo->isShowing() = false;
	}
}

void CarouselComponent::onScreenSaverActivate()
{
	mScreensaverActive = true;
}

void CarouselComponent::onScreenSaverDeactivate()
{
	mScreensaverActive = false;
}

void CarouselComponent::topWindow(bool isTop)
{
	mDisable = !isTop;
}

IBindable* CarouselComponent::getActiveObject()
{
	if (mCursor < 0 || mCursor >= (int)mEntries.size())
		return nullptr;

	return mEntries[mCursor].object;
}

void CarouselComponent::add(const std::string& name, IBindable* obj, bool preloadLogo)
{
	typename IList<CarouselComponentData, IBindable*>::Entry entry;
	entry.name = name;
	entry.object = obj;
	entry.data.logo = nullptr;

	static_cast<IList<CarouselComponentData, IBindable*>*>(this)->add(entry);

	if (preloadLogo)
		ensureLogo(mEntries.at(mEntries.size() - 1));
}

std::shared_ptr<GuiComponent> CarouselComponent::getLogo(int index)
{
	if (index >= 0 && index < (int)mEntries.size())
		return mEntries.at(index).data.logo;

	return nullptr;
}

CarouselItemTemplate::CarouselItemTemplate(const std::string& name, Window* window) : GuiComponent(window)
{
	mName = name;
}

void CarouselItemTemplate::loadTemplatedChildren(const ThemeData::ThemeElement* elem)
{
	loadThemedChildren(elem);
}

bool CarouselItemTemplate::selectStoryboard(const std::string& name)
{
	bool selected = false;

	for (auto child : enumerateExtraChildrens())
		selected |= child->selectStoryboard(name);

	return GuiComponent::selectStoryboard(name) || selected;
}

void CarouselItemTemplate::deselectStoryboard(bool restoreinitialProperties)
{
	for (auto child : enumerateExtraChildrens())
		child->deselectStoryboard(restoreinitialProperties);

	GuiComponent::deselectStoryboard(restoreinitialProperties);
}

void CarouselItemTemplate::startStoryboard()
{
	for (auto child : enumerateExtraChildrens())
		child->startStoryboard();

	GuiComponent::startStoryboard();
}

bool CarouselItemTemplate::storyBoardExists(const std::string& name, const std::string& propertyName)
{
	for (auto child : enumerateExtraChildrens())
		if (child->storyBoardExists(name, propertyName))
			return true;

	return GuiComponent::storyBoardExists(name, propertyName);
}

void CarouselItemTemplate::updateBindings(IBindable* bindable)
{
	if (bindable != nullptr)
	{
		auto childs = enumerateExtraChildrens();

		if (Utils::String::containsIgnoreCase(mName, _U("\uF006 ")))
		{
			bool hasFavorite = false;

			for (auto comp : childs)
			{
				for (const auto& xp : comp->getBindingExpressions())
				{
					if (xp.second.find("{game:favorite}") != std::string::npos)
					{
						hasFavorite = true;
						break;
					}
				}
			}

			if (hasFavorite)
				mName = Utils::String::replace(mName, _U("\uF006 "), "");
		}

		std::vector<IBindable*> bindables;

		IBindable* currentParent = bindable;

		for (auto comp : childs)
		{
			auto id = comp->getTag();
			if (id.empty() || id == comp->getThemeTypeName())
				continue;

			IBindable* bindable = new ComponentBinding(comp, currentParent);
			bindables.push_back(bindable);

			currentParent = bindable;
		}

		GridTemplateBinding localBinding(this, mName, currentParent);
		GuiComponent::updateBindings(&localBinding);

		for (auto bindable : bindables)
			delete bindable;
	}
	else
	{
		GridTemplateBinding localBinding(this, mName, nullptr);
		GuiComponent::updateBindings(&localBinding);
	}
}

void CarouselItemTemplate::loadFromString(const std::string& xml, std::map<std::string, std::string>* map)
{
	std::map<std::string, std::string> defMap;
	std::map<std::string, std::string>* mapPtr = map ? map : &defMap;

	std::string dataXML = R"=====(
			<theme>
				<formatVersion>7</formatVersion>
				<view name="basic">
					<container name="default" extra="true">
			)=====" +
	    xml +
	    R"=====(</container>
				</view>
			</theme>
			)=====";

	auto theme = ThemeData::getMenuTheme();

	(*mapPtr)["menu.text.color"] = Utils::String::toHexString(theme->Text.color);
	(*mapPtr)["menu.text.selectedcolor"] = Utils::String::toHexString(theme->Text.selectedColor);
	(*mapPtr)["menu.text.font.path"] = theme->Text.font->getPath();
	(*mapPtr)["menu.text.font.size"] = std::to_string(theme->Text.font->getSize() / ((float)Math::min(Renderer::getScreenHeight(), Renderer::getScreenWidth())));
	(*mapPtr)["menu.textsmall.color"] = Utils::String::toHexString(theme->TextSmall.color);
	(*mapPtr)["menu.textsmall.font.path"] = theme->TextSmall.font->getPath();
	(*mapPtr)["menu.textsmall.font.size"] = std::to_string(theme->TextSmall.font->getSize() / ((float)Math::min(Renderer::getScreenHeight(), Renderer::getScreenWidth())));
	(*mapPtr)["menu.textsmall.selectedcolor"] = Utils::String::toHexString(theme->TextSmall.selectedColor);

	try
	{
		ThemeData themeData(true);
		themeData.loadFile("default", *mapPtr, dataXML, false);
		auto elem = themeData.getElement("basic", "default", "container");
		if (elem)
			loadTemplatedChildren(elem);
	}
	catch (...)
	{
		LOG(LogError) << "CarouselItemTemplate::loadFromString failed";
	}
}

void CarouselItemTemplate::playDefaultActivationStoryboard(bool activation)
{
	if (selectStoryboard(activation ? "activate" : "deactivate") || selectStoryboard())
	{
		startStoryboard();
		update(0);
	}
}

void CarouselComponent::setThemedContext(const std::string& logoName, const std::string& logoTextName, const std::string& elementName, const std::string& className, CarouselType type, CarouselImageSource source)
{
	mThemeLogoName = logoName;
	mThemeLogoTextName = logoTextName;
	mThemeElementName = elementName;
	mThemeClass = className;
	mOptions->kind = static_cast<uint8_t>(type);
	mImageSource = source;
}

CarouselType CarouselComponent::getType() const
{
	return static_cast<CarouselType>(mOptions->kind);
}

bool CarouselComponent::isWheel() const
{
	return getType() == CarouselType::VERTICAL_WHEEL || getType() == CarouselType::HORIZONTAL_WHEEL;
}

bool CarouselComponent::isVertical() const
{
	return getType() == CarouselType::VERTICAL || getType() == CarouselType::VERTICAL_WHEEL;
}

Vector2f CarouselComponent::getLogoSize() const
{
	return Vector2f(mOptions->logo[0], mOptions->logo[1]);
}
