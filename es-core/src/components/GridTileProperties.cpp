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

// Parses image properties for the default/selected/video-playing states.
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

// Parses label properties for each tile state.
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

// Parses nine-patch background properties.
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
