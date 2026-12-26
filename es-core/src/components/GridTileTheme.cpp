#include "GridTileComponent.h"

#include "resources/TextureResource.h"
#include "ThemeData.h"

#include <algorithm>

#include "animations/LambdaAnimation.h"
#include "ImageIO.h"

#include "components/VideoVlcComponent.h"
#include "utils/FileSystemUtil.h"

#include "Settings.h"
#include "ImageGridComponent.h"

#define VIDEODELAY 100

static EsTileFit getFit(const std::string& sizeMode)
{
	if (sizeMode == "maxSize")
		return ES_TILE_INSIDE;
	if (sizeMode == "minSize")
		return ES_TILE_COVER;
	return sizeMode == "size" ? ES_TILE_STRETCH : ES_TILE_OTHER;
}

static void read(const ThemeData::ThemeElement* elem, const char* property, float (&out)[2])
{
	if (elem->has(property))
		std::copy_n(&elem->get<Vector2f>(property).x(), 2, out);
}

template <typename T>
static void read(const ThemeData::ThemeElement* elem, const char* property, T& out)
{
	if (elem->has(property))
		out = elem->get<T>(property);
}

void GridTileComponent::applyThemeToLook(const ThemeData::ThemeElement* elem, EsTileKind kind)
{
	if (elem == nullptr)
		return;

	EsTileLook& look = mOptions->looks[kind];
	Vector2f screen = Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());

	if (elem->has("size"))
	{
		const Vector2f size = elem->get<Vector2f>("size") * screen;
		std::copy_n(&size.x(), 2, look.size);
	}

	if (elem->has("padding"))
	{
		auto padding = elem->get<Vector4f>("padding");

		if (abs(padding.x()) < 1 && abs(padding.y()) < 1 && abs(padding.w()) < 1 && abs(padding.y()) < 1)
			padding *= screen;
		std::copy_n(&padding.x(), 4, look.padding);
	}

	if (elem->has("selectionMode"))
		look.isAroundPicture = elem->get<std::string>("selectionMode") == "image";

	// Retrocompatibility for Background properties
	GridNinePatchProperties& background = mAssets[kind].Background;
	if (elem->has("backgroundImage"))
		background.setImagePath(elem->get<std::string>("backgroundImage"));

	read(elem, "backgroundCornerSize", background.cornerSize);
	read(elem, "backgroundColor", background.centerColor);
	read(elem, "backgroundColor", background.edgeColor);
	read(elem, "backgroundCenterColor", background.centerColor);
	read(elem, "backgroundEdgeColor", background.edgeColor);

	// Retrocompatibility for Image properties
	EsTilePictureLook& picture = look.pictures[ES_TILE_PICTURE];
	read(elem, "reflexion", picture.reflection);
	read(elem, "imageColor", picture.color);
	read(elem, "imageColor", picture.colorEnd);

	if (elem->has("imageSizeMode"))
		picture.fit = getFit(elem->get<std::string>("imageSizeMode"));
}

bool GridTileComponent::applyThemeToPicture(const ThemeData::ThemeElement* elem, EsTileKind kind, EsTilePart part)
{
	if (!elem)
		return false;

	EsTilePictureLook& look = mOptions->looks[kind].pictures[part];
	look.isThere = true;

	read(elem, "origin", look.origin);
	read(elem, "pos", look.place);

	for (const char* sizeMode : { "size", "minSize", "maxSize" })
	{
		if (!elem->has(sizeMode))
			continue;

		look.fit = getFit(sizeMode);
		read(elem, sizeMode, look.size);
		break;
	}

	read(elem, "color", look.color);
	read(elem, "color", look.colorEnd);
	read(elem, "colorEnd", look.colorEnd);
	read(elem, "reflexion", look.reflection);
	read(elem, "roundCorners", look.roundCorners);

	ThemeData::parseCustomShader(elem, &mAssets[kind].Shaders[part]);

	return true;
}

bool GridTileComponent::applyThemeToLabel(const ThemeData::ThemeElement* elem, EsTileKind kind)
{
	if (!elem)
		return false;

	EsTileLabelLook& look = mOptions->looks[kind].label;
	look.isThere = true;
	look.isVisible = true;

	read(elem, "visible", look.isVisible);
	read(elem, "pos", look.place);
	read(elem, "size", look.size);
	if (elem->has("size") && look.size[1] == 0)
		look.isVisible = false;

	read(elem, "color", look.color);
	read(elem, "backgroundColor", look.backColor);
	read(elem, "glowColor", look.glowColor);
	read(elem, "glowSize", look.glowSize);
	read(elem, "fontSize", look.fontSize);
	read(elem, "fontPath", mAssets[kind].FontPath);
	read(elem, "singleLineScroll", look.autoScroll);

	return true;
}

bool GridNinePatchProperties::applyTheme(const ThemeData::ThemeElement* elem)
{
	if (!elem)
	{
		Visible = false;
		return false;
	}

	Loaded = true;
	Visible = true;

	if (elem && elem->has("visible"))
		Visible = elem->get<bool>("visible");
	/*
	if (elem && elem->has("pos"))
	    pos = elem->get<Vector2f>("pos");

	if (elem && elem->has("size"))
	    size = elem->get<Vector2f>("size");
	    */
	if (elem && elem->has("color"))
		centerColor = edgeColor = elem->get<unsigned int>("color");

	if (elem && elem->has("centerColor"))
		centerColor = elem->get<unsigned int>("centerColor");

	if (elem && elem->has("edgeColor"))
		edgeColor = elem->get<unsigned int>("edgeColor");

	if (elem && elem->has("cornerSize"))
		cornerSize = elem->get<Vector2f>("cornerSize");

	if (elem && elem->has("path"))
		setImagePath(elem->get<std::string>("path"));

	if (elem && elem->has("animateColor"))
		animateColor = elem->get<unsigned int>("animateColor");

	if (elem && elem->has("animateColorTime"))
		animateTime = elem->get<float>("animateColorTime");

	if (elem && elem->has("padding"))
		padding = elem->get<Vector4f>("padding");

	return true;
}

// Applies the grid-level theme, then delegates media, image and text
// parsing to the helpers below.
void GridTileComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	if (mSize == Vector2f::Zero())
		setSize(getDefaultTileSize());

	resetProperties();

	const ThemeData::ThemeElement* grid = theme->getElement(view, view == "system" ? "imagegrid" : "gamegrid", "imagegrid");
	if (grid != nullptr && applyThemeItemTemplate(theme, view, grid))
		return;

	applyThemeVideo(theme, view);

	// Apply theme to the default gridtile
	const ThemeData::ThemeElement* elem = theme->getElement(view, "default", "gridtile");
	if (elem)
	{
		applyThemeToLook(elem, ES_TILE_DEFAULT);
		applyThemeToLook(elem, ES_TILE_SELECTED);
		loadThemedChildren(elem);
	}

	// Apply theme to the selected gridtile
	applyThemeToLook(theme->getElement(view, "selected", "gridtile"), ES_TILE_SELECTED);

	applyThemeImages(theme, view);
	applyThemeTextAndBackground(theme, view, element, properties);
}

// Made this a static function because the ImageGridComponent need to know the default tile size
// to calculate the grid dimension before it instantiate the GridTileComponents
