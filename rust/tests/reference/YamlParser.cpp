// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

// The C++ code of YamlFile that es-utils/src/yaml.rs replaced.
#include "YamlFile.h"

#include "YamlText.h"

#include <optional>
#include <sstream>
#include <utility>
#include <vector>

namespace es::launcher::reference
{
	namespace
	{
		struct Line
		{
			int indent;
			std::string text;   // without the indent nor the end of line
		};

		// Splits "key: value" (or "key:"): the key unquoted and the raw value. Nothing for
		// a line that is no map entry. A quoted key is scanned to its closing quote, since
		// it may contain a colon; a plain key ends at the first colon followed by a space.
		std::optional<std::pair<std::string, std::string>> splitEntry(std::string_view text)
		{
			size_t end = std::string_view::npos;
			if (!text.empty() && (text.front() == '"' || text.front() == '\''))
			{
				char q = text.front();
				for (size_t i = 1; i < text.size(); ++i)
				{
					if (q == '"' && text[i] == '\\')
						++i;
					else if (text[i] == q)
					{
						if (q == '\'' && i + 1 < text.size() && text[i + 1] == '\'')
							++i;
						else
						{
							end = i + 1;
							break;
						}
					}
				}
				if (end == std::string_view::npos || end >= text.size() || text[end] != ':')
					return std::nullopt;
			}
			else
			{
				for (size_t i = 0; i < text.size(); ++i)
				{
					if (text[i] == ':' && (i + 1 == text.size() || text[i + 1] == ' '))
					{
						end = i;
						break;
					}
				}
				if (end == std::string_view::npos || end == 0)
					return std::nullopt;
			}

			std::string key = yaml::unquote(text.substr(0, end));
			std::string value(yaml::trim(text.substr(end + 1)));
			return std::make_pair(key, value);
		}

		bool isSequenceItem(std::string_view text)
		{
			return text == "-" || text.starts_with("- ");
		}
	}   // namespace

	struct Parser
	{
		std::vector<Line> lines;
		size_t pos = 0;
	};

	// Parse the entries of one map until a line belongs to the parent. A malformed line is
	// skipped rather than rejected, because emulators tolerate hand-edited files and the
	// launcher must not lose the rest of the document. A value too complex to model (a
	// sequence or a multi-line scalar) is kept as written, with its indentation relative
	// to the key, so that writing the file back reproduces it.
	static void parseMap(Parser& p, int indent, auto& nodes, auto makeNode)
	{
		while (p.pos < p.lines.size())
		{
			const Line& line = p.lines[p.pos];
			if (line.indent < indent)
				return;

			auto entry = splitEntry(line.text);
			if (line.indent > indent || !entry)
			{
				// not an entry of this map: skipped (a stray line of a malformed file)
				++p.pos;
				continue;
			}
			++p.pos;

			auto& node = makeNode(nodes, entry->first);
			node.scalar = entry->second;

			bool block = node.scalar.empty() || node.scalar == "|" || node.scalar == ">" || node.scalar.starts_with("|") || node.scalar.starts_with(">");
			if (!block || p.pos >= p.lines.size())
				continue;

			const Line& next = p.lines[p.pos];
			bool deeper = next.indent > indent;
			bool sequence = isSequenceItem(next.text) && next.indent >= indent;

			if (node.scalar.empty() && deeper && !isSequenceItem(next.text))
			{
				node.isMap = true;
				parseMap(p, next.indent, node.children, makeNode);
			}
			else if (deeper || sequence)
			{
				// kept as written: every line deeper than the key, and the items of a sequence
				// written at the key's own indent (yaml-cpp does not, others do)
				while (p.pos < p.lines.size())
				{
					const Line& kept = p.lines[p.pos];
					if (kept.indent > indent || (kept.indent == indent && isSequenceItem(kept.text) && sequence))
					{
						node.kept.push_back(std::string(kept.indent - indent, ' ') + kept.text);
						++p.pos;
					}
					else
						break;
				}
			}
		}
	}

	// Split the text into significant lines first: a UTF-8 BOM is dropped, CRLF is read as
	// LF, and blank lines, comments and document markers are ignored. The indentation of a
	// line is kept as the number of leading spaces, which is what makes the maps.
	YamlFile YamlFile::parse(std::string_view text)
	{
		Parser p;
		std::istringstream in{ std::string(text) };
		std::string raw;
		bool first = true;
		while (std::getline(in, raw))
		{
			if (first && raw.starts_with("\xEF\xBB\xBF"))
				raw.erase(0, 3);
			first = false;

			if (!raw.empty() && raw.back() == '\r')
				raw.pop_back();

			size_t indent = raw.find_first_not_of(' ');
			if (indent == std::string::npos)
				continue;   // blank
			std::string_view body = std::string_view(raw).substr(indent);
			if (body.starts_with('#') || body == "---" || body == "...")
				continue;
			p.lines.push_back({ static_cast<int>(indent), std::string(yaml::trim(body)) });
		}

		YamlFile file;
		auto makeNode = [](std::vector<Node>& nodes, const std::string& key) -> Node&
		{
			if (Node* existing = find(nodes, key))
			{
				// a duplicate key: the last one wins, as in yaml-cpp
				*existing = Node{};
				existing->key = key;
				return *existing;
			}
			nodes.push_back(Node{});
			nodes.back().key = key;
			return nodes.back();
		};
		if (!p.lines.empty())
			parseMap(p, p.lines.front().indent, file.mRoot, makeNode);
		return file;
	}
}   // namespace es::launcher::reference
