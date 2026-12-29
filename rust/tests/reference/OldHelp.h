#pragma once

// What HelpComponent did before it was written in Rust, for the parity test.

#include "reference/OldMenuControls.h"

#include "TestFonts.h"
#include "TestTextures.h"
#include "WidgetRecorder.h"
#include "es_rust_bars.h"
#include "es_rust_fonts.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <memory>
#include <string>
#include <vector>

namespace OldHelp
{
	struct Prompt
	{
		std::string icon;
		std::string text;
	};

	struct Setup
	{
		float screen[2] = { 1280, 720 };
		unsigned int iconColor = 0xFFFFFFFF;
		unsigned int textColor = 0xFFFFFFFF;
		unsigned int glowColor = 0;
		unsigned int glowSize = 0;
		Vector2f glowOffset = Vector2f::Zero();
		Vector2f position = Vector2f::Zero();
		Vector2f origin = Vector2f::Zero();
		bool isRtl = false;
		bool show = true;
		bool drawClock = false;
		bool clock12 = false;
	};

	struct Entry
	{
		std::unique_ptr<OldMenuControls::Image> icon;
		EsDrawnText* text = nullptr;
		Vector2f textSize;
		Vector2f iconPos;
		Vector2f textPos;

		~Entry()
		{
			if (text != nullptr)
				es_drawn_text_close(text);
		}
	};

	struct Help
	{
		Help(const TestTextures& textures, EsFont* font, const Setup& setup, const std::vector<Prompt>& prompts) :
		    mSetup(setup), mFont(font)
		{
			if (!setup.show || prompts.empty())
				return;

			const float height = static_cast<float>(static_cast<int>(es_font_letter_height(mFont) * 1.25f + 0.5f));
			mHeight = height;
			const std::string clock = setup.clock12 ? "__00:00_AM_" : "__00:00_";
			const float clockWidth = setup.drawClock ? es_font_text_size(mFont, Utils::RustText::view(clock), 1.5f, 0.0f).width : 0.0f;

			std::vector<EsHelpWidths> widths;
			widths.reserve(prompts.size());
			for (const Prompt& prompt : prompts)
			{
				auto entry = std::make_unique<Entry>();
				entry->icon = std::make_unique<OldMenuControls::Image>(textures.old);
				entry->icon->setImage(prompt.icon);
				entry->icon->setColorShift(setup.iconColor);
				entry->icon->setResize(0.0f, height);

				std::string text = Utils::String::toUpper(prompt.text);
				if (setup.screen[1] != 0.0f && setup.screen[0] / setup.screen[1] < 1.4f)
				{
					size_t end = text.find_first_of("/(");
					if (end != std::string::npos)
						text.resize(end);
				}
				const EsTextSize size = es_font_text_size(mFont, Utils::RustText::view(text), 1.5f, 0.0f);
				entry->textSize = Vector2f(size.width, size.height);

				if (!text.empty())
				{
					const EsTextStyle style = { { 0.0f, 0.0f }, size.width, 1.5f, 0.0f, setup.textColor, static_cast<uint8_t>(setup.isRtl ? 2 : 0) };
					entry->text = es_font_write(mFont, Utils::RustText::view(text), &style);
				}

				widths.push_back({ entry->icon->getSize().x(), entry->textSize.x() });
				mEntries.push_back(std::move(entry));
			}

			const float width = es_help_place({ widths.data(), widths.size() }, setup.screen[0], clockWidth, setup.isRtl, &mColumns, [](void* out, const EsHelpColumns* prompt)
			    { static_cast<std::vector<EsHelpColumns>*>(out)->push_back(*prompt); });
			mWidth = width;

			std::vector<float> columnX(4 * mColumns.size(), 0.0f);
			std::vector<float> columnWidths(4 * mColumns.size(), 0.0f);
			float x = 0.0f;
			for (size_t i = 0; i < mColumns.size(); ++i)
			{
				for (size_t part = 0; part < 4; ++part)
				{
					columnX[i * 4 + part] = x;
					columnWidths[i * 4 + part] = mColumns[i].widths[part] * width;
					x += columnWidths[i * 4 + part];
				}
			}
			mColumnWidths = std::move(columnWidths);

			for (size_t i = 0; i < mColumns.size(); ++i)
			{
				const EsHelpColumns& column = mColumns[i];
				Entry& entry = *mEntries[column.prompt];
				entry.iconPos = Vector2f(columnX[column.icon], 0.0f);
				entry.textPos = Vector2f(columnX[column.text] + (mColumnWidths[column.text] - entry.textSize.x()) / 2.0f, (height - entry.textSize.y()) / 2.0f);
				mPlaced.push_back(column.prompt);
			}
			mActive = true;
		}

		void draw(WidgetRecorder& recorder, const Vector2f& parent, unsigned char opacity) const
		{
			if (!mActive)
				return;
			const float baseX = parent.x() + mSetup.position.x() - mSetup.origin.x() * mWidth;
			const float baseY = parent.y() + mSetup.position.y() - mSetup.origin.y() * mHeight;

			for (size_t index : mPlaced)
			{
				Entry& entry = *mEntries[index];
				entry.icon->setOpacity(opacity);
				entry.icon->setPosition(entry.iconPos.x(), entry.iconPos.y());
				entry.icon->draw(recorder, Vector2f(baseX, baseY));
			}

			TestFonts::recorder() = &recorder;
			for (size_t index : mPlaced)
			{
				Entry& entry = *mEntries[index];
				if (entry.text == nullptr)
					continue;
				const float x = baseX + entry.textPos.x();
				const float y = baseY + entry.textPos.y();
				recorder.drawings.push_back({ 'm', { x, y }, {} });
				es_drawn_text_set_color(entry.text, es_color_fade_text(mSetup.textColor, opacity), nullptr);
				Transform4x4f matrix = Transform4x4f::Identity();
				matrix.translate(Vector3f(x, y, 0.0f));
				const EsTextGlow glow = { mSetup.glowSize, mSetup.glowColor, { mSetup.glowOffset.x(), mSetup.glowOffset.y() }, opacity };
				es_drawn_text_draw_at(entry.text, reinterpret_cast<const float (*)[16]>(&matrix.r0().x()), &glow, nullptr);
			}
			TestFonts::recorder() = nullptr;
		}

		Setup mSetup;
		EsFont* mFont;
		std::vector<std::unique_ptr<Entry>> mEntries;
		std::vector<EsHelpColumns> mColumns;
		std::vector<float> mColumnWidths;
		std::vector<size_t> mPlaced;
		float mWidth = 0.0f;
		float mHeight = 0.0f;
		bool mActive = false;
	};
}   // namespace OldHelp
