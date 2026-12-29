#pragma once

// What MultiLineMenuEntry did before its logic was written in Rust, for the parity test.

#include <string>

namespace OldMultiLineMenuEntry
{
	constexpr unsigned char SUBSTRING_OPACITY = 192;

	struct Layout
	{
		float heights[2] = { 0.0f, 0.0f };
		float size[2] = { 0.0f, 0.0f };
		bool isPercent = false;
	};

	inline Layout makeLayout(float textHeight, float substringHeight, bool descriptionEmpty, float width)
	{
		Layout layout;
		layout.size[0] = width;
		if (descriptionEmpty)
		{
			layout.heights[0] = textHeight;
			layout.heights[1] = 0.0f;
			layout.size[1] = textHeight;
		}
		else
		{
			const float height = textHeight + substringHeight;
			layout.heights[0] = (textHeight * 0.9) / height;
			layout.heights[1] = (substringHeight * 1.1) / height;
			layout.size[1] = height;
			layout.isPercent = true;
		}
		return layout;
	}

	struct Entry
	{
		bool multiLine = false;
		bool sizeChanging = false;
		bool descriptionEmpty = true;

		Entry(bool multiLine_, const std::string& description)
		    : multiLine(multiLine_), descriptionEmpty(description.empty()) {}

		Layout layout(float width, float textHeight, float substringHeight) const
		{
			return makeLayout(textHeight, substringHeight, descriptionEmpty, width);
		}

		void setDescription(const std::string& description)
		{
			descriptionEmpty = description.empty();
		}

		bool beginSizeChange(bool hasSubstring, float width)
		{
			if (multiLine && hasSubstring && width > 0.0f && !sizeChanging)
			{
				sizeChanging = true;
				return true;
			}
			return false;
		}

		void endSizeChange()
		{
			sizeChanging = false;
		}

		// scroll: 0 for NONE, 1 for HORIZONTAL. Returns false when the description keeps its scrolling.
		bool focus(bool hasSubstring, bool gained, int& scroll) const
		{
			if (multiLine || !hasSubstring)
				return false;
			scroll = gained ? 1 : 0;
			return true;
		}
	};
}   // namespace OldMultiLineMenuEntry
