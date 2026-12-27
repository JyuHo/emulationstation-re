// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "util/Text.h"
// The C++ code of YamlFile that es-utils/src/yaml.rs replaced.
#include "YamlFile.h"

#include <algorithm>
#include <cctype>

namespace es::launcher::reference
{
	std::string YamlFile::quote(std::string_view value)
	{
		const std::string folded = util::lower(value);

		bool plain = !value.empty() && std::string_view("!&*-?{}[],#|>@`\"'%: ").find(value.front()) == std::string_view::npos && value.back() != ' ' && value.back() != ':' && value.find(": ") == std::string_view::npos && value.find(" #") == std::string_view::npos && value.find('\n') == std::string_view::npos && value.find('\t') == std::string_view::npos && folded != "null" && folded != "~" && folded != "true" && folded != "false" && folded != "yes" && folded != "no" && folded != "on" && folded != "off";
		if (plain)
			return std::string(value);

		std::string out = "\"";
		for (char c : value)
		{
			if (c == '"' || c == '\\')
				out += '\\';
			if (c == '\n')
				out += "\\n";
			else if (c == '\t')
				out += "\\t";
			else
				out += c;
		}
		out += '"';
		return out;
	}

	void YamlFile::write(const std::vector<Node>& nodes, int indent, std::string& out)
	{
		std::string pad(indent, ' ');
		for (const Node& node : nodes)
		{
			out += pad + quote(node.key) + ":";
			if (node.isMap)
			{
				if (node.children.empty())
					out += " {}\n";
				else
				{
					out += '\n';
					write(node.children, indent + 2, out);
				}
				continue;
			}

			if (!node.scalar.empty())
				out += " " + node.scalar;
			out += '\n';
			for (const std::string& kept : node.kept)
				out += pad + kept + '\n';
		}
	}

	std::string YamlFile::toString() const
	{
		std::string out;
		write(mRoot, 0, out);
		return out;
	}
}   // namespace es::launcher::reference
