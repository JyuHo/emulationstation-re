#pragma once
#ifndef ES_APP_ONLINE_ONLINE_CANVAS_H
#define ES_APP_ONLINE_ONLINE_CANVAS_H

#include "math/Transform4x4f.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"

#include <map>
#include <memory>
#include <string>
#include <tuple>

class TextureResource;

struct OnlineArea
{
	float x = 0;
	float y = 0;
	float w = 0;
	float h = 0;

	OnlineArea inside(float margin) const
	{
		return { x + margin, y + margin, w - 2 * margin, h - 2 * margin };
	}
};

struct OnlineStyle
{
	float size;
	unsigned int color;
	Alignment align = ALIGN_LEFT;
	bool isTitle = false;   // in the letters of the titles
};

// Draws the full pages of ES-ONLINE. They are designed for 1920 x 1080, and keep their proportions in the middle of any screen.
class OnlineCanvas
{
  public:
	static constexpr float WIDTH = 1920;
	static constexpr float HEIGHT = 1080;

	void begin(const Transform4x4f& transform);

	// The whole screen, wider or higher than the page
	OnlineArea screen() const;
	Renderer::Rect toScreen(const OnlineArea& area) const;

	void fill(const OnlineArea& area, unsigned int color) const;
	void card(const OnlineArea& area, unsigned int color, float cut = 24) const;             // two corners are cut
	void stripes(const OnlineArea& area, float width) const;                                 // darker, over a colour
	void slope(const OnlineArea& area, float top, float bottom, unsigned int color) const;   // its left side goes from "top" to "bottom"

	// On one line, smaller when it is too long. In the middle of the height
	void text(const std::string& text, const OnlineArea& area, const OnlineStyle& style);
	// On several lines, from the top. Gives the height that it takes
	float paragraph(const std::string& text, const OnlineArea& area, const OnlineStyle& style);

	// Our small pictures, with sharp pixels, on the bottom of the area
	void sprite(const std::string& file, const OnlineArea& area, bool isMirrored = false, unsigned int tint = 0xFFFFFFFF);
	// Fills the area, and cuts what is too wide. False while there is nothing to show
	bool picture(const std::string& file, const OnlineArea& area, unsigned int tint = 0xFFFFFFFF);

  private:
	struct Line
	{
		std::shared_ptr<Font> font;
		std::unique_ptr<TextCache> cache;
		Vector2f size;
	};

	const std::shared_ptr<Font>& font(const OnlineStyle& style, float size);
	const Line& line(const std::string& text, const OnlineStyle& style, float width, bool isWrapped);
	const std::shared_ptr<TextureResource>& texture(const std::string& file, bool isSharp);
	void draw(const Line& line, float x, float y) const;
	void quad(const OnlineArea& area, const OnlineArea& source, unsigned int tint) const;

	Transform4x4f mTransform = Transform4x4f::Identity();
	float mUnit = 1;
	float mLeft = 0;
	float mTop = 0;
	std::map<std::pair<int, bool>, std::shared_ptr<Font>> mFonts;
	std::map<std::tuple<std::string, unsigned int, int, int, bool>, Line> mLines;
	std::map<std::string, std::shared_ptr<TextureResource>> mTextures;
};

#endif   // ES_APP_ONLINE_ONLINE_CANVAS_H
