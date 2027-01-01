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
#include "utils/RustText.h"
#include "es_rust_core_components_a.h"
#include "es_rust_core_grid_image.h"

#define VIDEODELAY 100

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

static unsigned int readColor(const ThemeData::ThemeElement* elem, const char* property, bool& has)
{
	has = elem->has(property);
	return has ? elem->get<unsigned int>(property) : 0;
}

void GridTileComponent::applyThemeToLook(const ThemeData::ThemeElement* elem, EsTileKind kind)
{
	if (elem == nullptr)
		return;

	EsTileLook& look = mOptions->looks[kind];
	const float screen[2] = { (float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight() };

	if (elem->has("size"))
	{
		const Vector2f value = elem->get<Vector2f>("size");
		const float size[2] = { value.x(), value.y() };
		float scaled[2];
		es_components_theme_scaled_pair(size, screen, scaled);
		std::copy_n(scaled, 2, look.size);
	}

	if (elem->has("padding"))
	{
		const Vector4f value = elem->get<Vector4f>("padding");
		const float padding[4] = { value.x(), value.y(), value.z(), value.w() };
		float scaled[4];
		es_tile_theme_padding(padding, screen, scaled);
		std::copy_n(scaled, 4, look.padding);
	}

	if (elem->has("selectionMode"))
		look.isAroundPicture = es_tile_selection_around_picture(Utils::RustText::view(elem->get<std::string>("selectionMode")));

	// Retrocompatibility for Background properties
	GridNinePatchProperties& background = mAssets[kind].Background;
	if (elem->has("backgroundImage"))
		background.setImagePath(elem->get<std::string>("backgroundImage"));

	read(elem, "backgroundCornerSize", background.cornerSize);
	bool hasColor = false;
	bool hasCenter = false;
	bool hasEdge = false;
	const unsigned int color = readColor(elem, "backgroundColor", hasColor);
	const unsigned int center = readColor(elem, "backgroundCenterColor", hasCenter);
	const unsigned int edge = readColor(elem, "backgroundEdgeColor", hasEdge);
	unsigned int colors[2];
	es_tile_theme_background_colors(background.centerColor, background.edgeColor, hasColor, color, hasCenter, center, hasEdge, edge, colors);
	background.centerColor = colors[0];
	background.edgeColor = colors[1];

	// Retrocompatibility for Image properties
	EsTilePictureLook& picture = look.pictures[ES_TILE_PICTURE];
	read(elem, "reflexion", picture.reflection);
	const unsigned int imageColor = readColor(elem, "imageColor", hasColor);
	es_tile_theme_picture_colors(picture.color, picture.colorEnd, hasColor, imageColor, false, 0, colors);
	picture.color = colors[0];
	picture.colorEnd = colors[1];

	if (elem->has("imageSizeMode"))
		picture.fit = static_cast<EsTileFit>(es_tile_fit_from_theme(Utils::RustText::view(elem->get<std::string>("imageSizeMode"))));
}

bool GridTileComponent::applyThemeToPicture(const ThemeData::ThemeElement* elem, EsTileKind kind, EsTilePart part)
{
	if (!elem)
		return false;

	EsTilePictureLook& look = mOptions->looks[kind].pictures[part];
	look.isThere = true;

	read(elem, "origin", look.origin);
	read(elem, "pos", look.place);

	const int8_t sizeMode = es_tile_picture_size_mode(elem->has("size"), elem->has("minSize"), elem->has("maxSize"));
	if (sizeMode >= 0)
	{
		static const char* const MODES[] = { "maxSize", "minSize", "size" };
		look.fit = static_cast<EsTileFit>(sizeMode);
		read(elem, MODES[sizeMode], look.size);
	}

	bool hasColor = false;
	bool hasColorEnd = false;
	const unsigned int color = readColor(elem, "color", hasColor);
	const unsigned int colorEnd = readColor(elem, "colorEnd", hasColorEnd);
	unsigned int colors[2];
	es_tile_theme_picture_colors(look.color, look.colorEnd, hasColor, color, hasColorEnd, colorEnd, colors);
	look.color = colors[0];
	look.colorEnd = colors[1];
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
	look.isVisible = es_tile_label_visible(look.isVisible, elem->has("size"), look.size[1]);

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
	const bool hasVisible = elem->has("visible");
	Visible = es_tile_nine_patch_visible(hasVisible, hasVisible && elem->get<bool>("visible"));
	/*
	if (elem->has("pos"))
	    pos = elem->get<Vector2f>("pos");

	if (elem->has("size"))
	    size = elem->get<Vector2f>("size");
	    */
	bool hasColor = false;
	bool hasCenter = false;
	bool hasEdge = false;
	const unsigned int color = readColor(elem, "color", hasColor);
	const unsigned int center = readColor(elem, "centerColor", hasCenter);
	const unsigned int edge = readColor(elem, "edgeColor", hasEdge);
	unsigned int colors[2];
	es_tile_theme_background_colors(centerColor, edgeColor, hasColor, color, hasCenter, center, hasEdge, edge, colors);
	centerColor = colors[0];
	edgeColor = colors[1];

	if (elem->has("cornerSize"))
		cornerSize = elem->get<Vector2f>("cornerSize");

	if (elem->has("path"))
		setImagePath(elem->get<std::string>("path"));

	if (elem->has("animateColor"))
		animateColor = elem->get<unsigned int>("animateColor");

	if (elem->has("animateColorTime"))
		animateTime = elem->get<float>("animateColorTime");

	if (elem->has("padding"))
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
