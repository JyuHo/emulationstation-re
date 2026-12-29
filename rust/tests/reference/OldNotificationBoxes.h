#pragma once

// What AsyncNotificationComponent and VolumeInfoComponent did before they were written in Rust, for the parity test.

#include "reference/OldMenuControls.h"

#include "TestFonts.h"
#include "TestTextures.h"
#include "WidgetRecorder.h"
#include "es_rust_fonts.h"
#include "es_rust_picture.h"
#include "es_rust_text.h"
#include "utils/RustText.h"

#include <algorithm>
#include <string>

namespace OldNotificationBoxes
{
	inline unsigned int fadeText(unsigned int color, unsigned char opacity)
	{
		const unsigned char alpha = color & 0xFF;
		return (color & 0xFFFFFF00) | ((alpha * opacity) / 255);
	}

	inline float textWidth(EsFont* font, const std::string& text)
	{
		return es_font_text_size(font, Utils::RustText::view(text), 1.5f, 0.0f).width;
	}

	// TextComponent with a fixed place, as the two notification components used it
	struct TextLine
	{
		EsFont* font;
		unsigned int color;
		int alignment;   // 0 for left, 1 for the middle
		std::string text;
		float width = 0.0f;
		float height = 0.0f;
		EsDrawnText* cache = nullptr;
		Vector2f cacheSize;

		TextLine(EsFont* font_, unsigned int color_, int alignment_) : font(font_), color(color_), alignment(alignment_) {}
		TextLine(const TextLine&) = delete;
		TextLine& operator=(const TextLine&) = delete;
		~TextLine()
		{
			release();
		}

		void release()
		{
			if (cache != nullptr)
			{
				es_drawn_text_close(cache);
				cache = nullptr;
			}
		}

		void setText(const std::string& value)
		{
			if (text == value)
				return;
			text = value;
			release();
		}

		void setBox(float w, float h)
		{
			if (width == w && height == h)
				return;
			width = w;
			height = h;
			release();
		}

		void ensure(unsigned char opacity)
		{
			if (cache != nullptr || text.empty())
				return;
			const int sx = static_cast<int>(width);
			const int sy = static_cast<int>(height);
			const bool multiLine = es_text_has_lines(0, false, height, sy, es_font_line(font, 1.5f));
			std::string content;
			if (!multiLine)
			{
				es_text_one_line(Utils::RustText::view(text), sx, true, font, [](void* context, EsText part)
				    { return es_font_text_size(static_cast<EsFont*>(context), part, 1.5f, 0.0f).width; }, &content, Utils::RustText::append);
			}
			else
				es_font_wrap(font, Utils::RustText::view(text), static_cast<float>(sx), 0.0f, &content, Utils::RustText::append);

			const EsTextStyle style = { { 0.0f, 0.0f }, static_cast<float>(sx), 1.5f, 0.0f, fadeText(color, opacity), static_cast<uint8_t>(alignment) };
			cache = es_font_write(font, Utils::RustText::view(content), &style);
			const EsTextSize size = es_drawn_text_size(cache);
			cacheSize = Vector2f(size.width, size.height);
		}

		// `boxX`, `boxY`: where the top left of the rectangle is on the screen. `scale`: of its parent, for the height.
		void draw(WidgetRecorder& recorder, float boxX, float boxY, float scale, unsigned char opacity)
		{
			if (text.empty() || (color & 0xFF) == 0)
				return;
			ensure(opacity);
			if (cache == nullptr)
				return;
			const float x = boxX;
			const float y = boxY + scale * (height - cacheSize.y()) / 2.0f;
			recorder.drawings.push_back({ 'm', { x, y }, {} });
			es_drawn_text_set_color(cache, fadeText(color, opacity), nullptr);
			TestFonts::recorder() = &recorder;
			Transform4x4f matrix = Transform4x4f::Identity();
			matrix.translate(Vector3f(x, y, 0.0f));
			const EsTextGlow glow = { 0, 0, { 0.0f, 0.0f }, opacity };
			es_drawn_text_draw_at(cache, reinterpret_cast<const float (*)[16]>(&matrix.r0().x()), &glow, nullptr);
			TestFonts::recorder() = nullptr;
		}
	};

	struct Volume
	{
		OldMenuControls::Frame frame;
		TextLine label;
		EsFont* font;
		unsigned int textColor;
		unsigned int smallColor;
		float padding;
		float paddingBar;
		float labelHeight;
		float labelY;
		Vector2f full;
		Vector2f framePos;
		int level = -1;

		Volume(const TestTextures& textures, EsFont* font_, bool isSmall, const std::string& backgroundPath, unsigned int edgeColor,
		    unsigned int centerColor, const float corner[2], unsigned int textColor_, unsigned int smallColor_) :
		    frame(textures.old, backgroundPath, corner), label(font_, textColor_, 1), font(font_), textColor(textColor_), smallColor(smallColor_)
		{
			padding = 1280.0f * 0.006f;
			paddingBar = isSmall ? 1280.0f * 0.02f : 1280.0f * 0.006f;
			const EsTextSize size100 = es_font_text_size(font, Utils::RustText::view(std::string("100%")), 1.5f, 0.0f);
			const float fullX = 2.0f * padding + size100.width;
			const float fullY = fullX * 2.5f;
			full = Vector2f(fullX, fullY);
			labelHeight = static_cast<float>(static_cast<int>(size100.height + padding));
			labelY = fullY - labelHeight;
			label.setBox(fullX, labelHeight);

			es_frame_set_edge(frame.mState.get(), edgeColor);
			es_frame_set_center(frame.mState.get(), centerColor);
			const float inside[2] = { full.x(), full.y() };
			const float place[2] = { 0.0f, 0.0f };
			const float more[2] = { -32.0f, -32.0f };
			float area[4];
			es_frame_around(frame.mState.get(), inside, place, more, area);
			framePos = Vector2f(area[0], area[1]);
			frame.mSize = Vector2f(area[2], area[3]);
			frame.setPosition(area[0], area[1]);
		}

		void setLevel(int value)
		{
			level = value;
			label.setText(value == 0 ? "X" : std::to_string(value) + "%");
		}

		void draw(WidgetRecorder& recorder, const Vector2f& parent, const Vector2f& position, const Vector2f& origin, unsigned char opacity, float scale)
		{
			// GuiComponent::getTransform for a scale and no rotation: the origin is [0.5, 0.5]
			const float tx = position.x() + (1.0f - scale) * 0.5f * full.x() - scale * origin.x() * full.x();
			const float ty = position.y() + (1.0f - scale) * 0.5f * full.y() - scale * origin.y() * full.y();
			const float bx = parent.x() + tx;
			const float by = parent.y() + ty;

			OldMenuControls::Frame& background = const_cast<OldMenuControls::Frame&>(frame);
			background.mState->place.opacity = opacity;
			background.mState->ambientOpacity = 255;
			es_frame_arrive(background.mState.get());
			background.render(recorder, Vector2f(bx + (scale - 1.0f) * framePos.x(), by + (scale - 1.0f) * framePos.y()));

			label.draw(recorder, bx, by + scale * labelY, scale, opacity);

			recorder.drawings.push_back({ 'm', { bx, by }, {} });
			const float x = padding + paddingBar;
			const float y = padding * 2.0f;
			const float w = full.x() - 2.0f * padding - 2.0f * paddingBar;
			const float h = full.y() - labelHeight - padding - padding;
			recorder.drawings.push_back({ 'r', { x, y, w, h }, { (textColor & 0xFFFFFF00) | (opacity / 2) } });
			const float px = (h * level) / 100.0f;
			recorder.drawings.push_back({ 'r', { x, y + h - px, w, px }, { (smallColor & 0xFFFFFF00) | opacity } });
		}
	};

	struct Async
	{
		OldMenuControls::Frame frame;
		TextLine title;
		TextLine game;
		TextLine action;   // unused when there is no action line
		bool hasAction;
		unsigned int textColor;
		float padding;
		float width;
		float gridHeight;
		float rowHeight;
		Vector2f full;
		Vector2f gridPos;
		Vector2f framePos;
		std::string pendingTitle;
		std::string pendingGame;
		std::string pendingAction;
		int percent = -1;

		Async(const TestTextures& textures, EsFont* font, bool actionLine, const std::string& backgroundPath, unsigned int edgeColor,
		    unsigned int centerColor, const float corner[2], unsigned int titleColor, unsigned int textColor_) :
		    frame(textures.old, backgroundPath, corner), title(font, titleColor, 0), game(font, textColor_, 0), action(font, textColor_, 0),
		    hasAction(actionLine), textColor(textColor_)
		{
			padding = 1280.0f * 0.01f;
			width = textWidth(font, "TEXT FOR SIZE CALCULATION TEST");
			const float line = es_font_line(font, 1.5f);

			gridHeight = line + line + (hasAction ? line : 0.0f);
			float fullHeight = 2.0f * padding + line;
			fullHeight += line;
			if (hasAction)
				fullHeight += line;
			full = Vector2f(width + 2.0f * padding, fullHeight);
			gridPos = Vector2f((full.x() - width) / 2.0f, (full.y() - gridHeight) / 2.0f);
			rowHeight = gridHeight / static_cast<float>(hasAction ? 3 : 2);

			title.setBox(width, rowHeight);
			game.setBox(width, rowHeight);
			if (hasAction)
				action.setBox(width, rowHeight);

			es_frame_set_edge(frame.mState.get(), edgeColor);
			es_frame_set_center(frame.mState.get(), centerColor);
			const float inside[2] = { full.x(), full.y() };
			const float place[2] = { 0.0f, 0.0f };
			const float more[2] = { -32.0f, -32.0f };
			float area[4];
			es_frame_around(frame.mState.get(), inside, place, more, area);
			framePos = Vector2f(area[0], area[1]);
			frame.mSize = Vector2f(area[2], area[3]);
			frame.setPosition(area[0], area[1]);
		}

		void draw(WidgetRecorder& recorder, const Vector2f& parent, const Vector2f& position, const Vector2f& origin, unsigned char opacity)
		{
			if (game.text != pendingGame)
				game.setText(pendingGame);
			if (hasAction && action.text != pendingAction)
				action.setText(pendingAction);
			if (title.text != pendingTitle)
				title.setText(pendingTitle);

			const float bx = parent.x() + position.x() - origin.x() * full.x();
			const float by = parent.y() + position.y() - origin.y() * full.y();

			OldMenuControls::Frame& background = const_cast<OldMenuControls::Frame&>(frame);
			background.mState->place.opacity = opacity;
			background.mState->ambientOpacity = 255;
			es_frame_arrive(background.mState.get());
			background.render(recorder, Vector2f(bx, by));

			recorder.drawings.push_back({ 'm', { bx, by }, {} });
			if (percent >= 0)
			{
				float fraction = static_cast<float>(percent / 100.0);
				if (fraction < 0.0f)
					fraction = 0.0f;
				else if (fraction > 1.0f)
					fraction = 1.0f;

				float lastY = 0.0f;
				for (int row = 1; row < (hasAction ? 3 : 2); ++row)
					lastY += rowHeight;
				const float x = gridPos.x();
				float y = gridPos.y() + lastY;
				const float w = width;
				const float lastHeight = rowHeight;
				const float h = lastHeight / 10.0f;
				y += lastHeight;
				recorder.drawings.push_back({ 'r', { x, y, w * fraction, h }, { fadeText(textColor, opacity) } });
			}

			float rowY = 0.0f;
			title.draw(recorder, bx + gridPos.x(), by + gridPos.y() + rowY, 1.0f, opacity);
			rowY += rowHeight;
			game.draw(recorder, bx + gridPos.x(), by + gridPos.y() + rowY, 1.0f, opacity);
			if (hasAction)
			{
				rowY += rowHeight;
				action.draw(recorder, bx + gridPos.x(), by + gridPos.y() + rowY, 1.0f, opacity);
			}
		}
	};
}   // namespace OldNotificationBoxes
