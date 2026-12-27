// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#pragma once

#include <string>
#include <string_view>

namespace es::launcher::reference::yaml
{
	// Remove spaces, tabs and a trailing carriage return from both ends of a line.
	inline std::string_view trim(std::string_view s)
	{
		while (!s.empty() && (s.front() == ' ' || s.front() == '\t'))
			s.remove_prefix(1);
		while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
			s.remove_suffix(1);
		return s;
	}

	// Turn a raw YAML scalar into its text: strip the quotes, resolve the escapes of a
	// double-quoted scalar and the doubled quotes of a single-quoted one. A plain scalar
	// is returned unchanged.
	inline std::string unquote(std::string_view raw)
	{
		raw = trim(raw);
		if (raw.size() >= 2 && raw.front() == '"' && raw.back() == '"')
		{
			std::string out;
			for (size_t i = 1; i + 1 < raw.size(); ++i)
			{
				if (raw[i] == '\\' && i + 2 < raw.size())
				{
					char c = raw[++i];
					out += c == 'n' ? '\n' : c == 't' ? '\t'
					                                  : c;
				}
				else
					out += raw[i];
			}
			return out;
		}
		if (raw.size() >= 2 && raw.front() == '\'' && raw.back() == '\'')
		{
			std::string out;
			for (size_t i = 1; i + 1 < raw.size(); ++i)
			{
				out += raw[i];
				if (raw[i] == '\'' && raw[i + 1] == '\'')
					++i;
			}
			return out;
		}
		return std::string(raw);
	}
}   // namespace es::launcher::reference::yaml
