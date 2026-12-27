// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

namespace es::launcher::util
{
	// text with its ASCII letters in lower case
	inline std::string lower(std::string_view text)
	{
		std::string result(text);
		std::ranges::transform(result, result.begin(), [](unsigned char c)
		    { return static_cast<char>(std::tolower(c)); });
		return result;
	}

	// text without the white space at both ends
	inline std::string trim(std::string_view text)
	{
		constexpr std::string_view space = " \t\r\n\f\v";
		const size_t begin = text.find_first_not_of(space);
		if (begin == std::string_view::npos)
			return {};

		const size_t end = text.find_last_not_of(space);
		return std::string(text.substr(begin, end - begin + 1));
	}
}   // namespace es::launcher::util
