#pragma once
#ifndef ES_CORE_COMPONENTS_STATUS_BAR_ITEM_H
#define ES_CORE_COMPONENTS_STATUS_BAR_ITEM_H

#include <memory>
#include <string>

class TextCache;
class TextureResource;

// A text of the status bar, that is kept while it stays the same
struct StatusBarText
{
	std::string text;
	float x = 0;
	std::shared_ptr<TextCache> cache;
};

// A pad, a gun, the network or the battery
struct StatusBarItem
{
	// Without a picture
	enum class Shape
	{
		None,
		Square,
		Round
	};

	std::shared_ptr<TextureResource> picture;
	unsigned int color;
	Shape shape;
	StatusBarText* text;   // nullptr without one
	std::string value;
};

#endif   // ES_CORE_COMPONENTS_STATUS_BAR_ITEM_H
