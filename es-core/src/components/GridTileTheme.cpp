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

void GridTileComponent::applyThemeToProperties(const ThemeData::ThemeElement* elem, GridTileProperties& properties)
{
	if (elem == nullptr)
		return;

	Vector2f screen = Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());

	if (elem->has("size"))
		properties.Size = elem->get<Vector2f>("size") * screen;

	if (elem->has("padding"))
	{
		properties.Padding = elem->get<Vector4f>("padding");

		if (abs(properties.Padding.x()) < 1 && abs(properties.Padding.y()) < 1 && abs(properties.Padding.w()) < 1 && abs(properties.Padding.y()) < 1)
			properties.Padding *= screen;
	}

	if (elem && elem->has("selectionMode"))
		properties.SelectionMode = elem->get<std::string>("selectionMode");

	// Retrocompatibility for Background properties
	if (elem->has("backgroundImage"))
		properties.Background.setImagePath(elem->get<std::string>("backgroundImage"));

	if (elem->has("backgroundCornerSize"))
		properties.Background.cornerSize = elem->get<Vector2f>("backgroundCornerSize");

	if (elem->has("backgroundColor"))
	{
		properties.Background.centerColor = elem->get<unsigned int>("backgroundColor");
		properties.Background.edgeColor = elem->get<unsigned int>("backgroundColor");
	}

	if (elem->has("backgroundCenterColor"))
		properties.Background.centerColor = elem->get<unsigned int>("backgroundCenterColor");

	if (elem->has("backgroundEdgeColor"))
		properties.Background.edgeColor = elem->get<unsigned int>("backgroundEdgeColor");

	// Retrocompatibility for Image properties
	if (elem && elem->has("reflexion"))
		properties.Image.reflexion = elem->get<Vector2f>("reflexion");

	if (elem->has("imageColor"))
		properties.Image.color = properties.Image.colorEnd = elem->get<unsigned int>("imageColor");

	if (elem && elem->has("imageSizeMode"))
		properties.Image.sizeMode = elem->get<std::string>("imageSizeMode");
}

bool GridImageProperties::applyTheme(const ThemeData::ThemeElement* elem)
{
	if (!elem)
		return false;

	Loaded = true;
	Visible = true;

	if (elem && elem->has("visible"))
		Visible = elem->get<bool>("visible");

	if (elem && elem->has("origin"))
		origin = elem->get<Vector2f>("origin");

	if (elem && elem->has("pos"))
		pos = elem->get<Vector2f>("pos");

	if (elem && elem->has("size"))
	{
		sizeMode = "size";
		size = elem->get<Vector2f>("size");
	}
	else if (elem && elem->has("minSize"))
	{
		sizeMode = "minSize";
		size = elem->get<Vector2f>("minSize");
	}
	else if (elem && elem->has("maxSize"))
	{
		sizeMode = "maxSize";
		size = elem->get<Vector2f>("maxSize");
	}

	if (elem && elem->has("color"))
		color = colorEnd = elem->get<unsigned int>("color");

	if (elem && elem->has("colorEnd"))
		colorEnd = elem->get<unsigned int>("colorEnd");

	if (elem && elem->has("reflexion"))
		reflexion = elem->get<Vector2f>("reflexion");

	if (elem && elem->has("roundCorners"))
		roundCorners = elem->get<float>("roundCorners");

	ThemeData::parseCustomShader(elem, &customShader);

	return true;
}

bool GridTextProperties::applyTheme(const ThemeData::ThemeElement* elem)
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

	if (elem && elem->has("pos"))
		pos = elem->get<Vector2f>("pos");

	if (elem && elem->has("size"))
	{
		size = elem->get<Vector2f>("size");
		if (size.y() == 0)
			Visible = false;
	}

	if (elem && elem->has("color"))
		color = elem->get<unsigned int>("color");

	if (elem && elem->has("backgroundColor"))
		backColor = elem->get<unsigned int>("backgroundColor");

	if (elem && elem->has("glowColor"))
		glowColor = elem->get<unsigned int>("glowColor");

	if (elem && elem->has("glowSize"))
		glowSize = elem->get<float>("glowSize");

	if (elem && elem->has("fontSize"))
		fontSize = elem->get<float>("fontSize");

	if (elem && elem->has("fontPath"))
		fontPath = elem->get<std::string>("fontPath");

	if (elem && elem->has("padding"))
		padding = elem->get<Vector4f>("padding");

	if (elem->has("singleLineScroll"))
		autoScroll = elem->get<bool>("singleLineScroll");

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
		applyThemeToProperties(elem, mDefaultProperties);
		applyThemeToProperties(elem, mSelectedProperties);
		loadThemedChildren(elem);
	}

	// Apply theme to the selected gridtile
	elem = theme->getElement(view, "selected", "gridtile");
	if (elem)
		applyThemeToProperties(elem, mSelectedProperties);

	applyThemeImages(theme, view);
	applyThemeTextAndBackground(theme, view, element, properties);
}

// Made this a static function because the ImageGridComponent need to know the default tile size
// to calculate the grid dimension before it instantiate the GridTileComponents
