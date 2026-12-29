#pragma once

// What ClockComponent did before its logic was written in Rust, for the parity test.

#include "es_rust_text.h"
#include "utils/RustText.h"

#include <functional>
#include <string>

namespace OldClock
{
	struct Result
	{
		bool visible = false;
		bool hasText = false;
		std::string text;
	};

	struct Clock
	{
		int elapsed = 0;

		Result update(int delta, bool drawClock, bool clock12, const std::function<EsDate()>& now)
		{
			Result result;
			result.visible = drawClock;
			if (!drawClock)
				return result;

			elapsed -= delta;
			if (elapsed <= 0)
			{
				const EsDate date = now();
				if (date.year > 100)
				{
					const char* format = clock12 ? "%I:%M %p" : "%H:%M";
					es_date_format(date, Utils::RustText::view(std::string(format)), &result.text, Utils::RustText::append);
					result.hasText = true;
				}
				elapsed = 1000;
			}
			return result;
		}
	};
}   // namespace OldClock
