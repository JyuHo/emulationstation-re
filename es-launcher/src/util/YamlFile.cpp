// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "util/YamlFile.h"

#include "util/Files.h"
#include "util/YamlText.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace es::launcher::util
{
	YamlFile YamlFile::load(const std::filesystem::path& path)
	{
		std::ifstream in(path, std::ios::binary);
		if (!in)
			return {};
		std::ostringstream text;
		text << in.rdbuf();
		return parse(text.str());
	}

	const YamlFile::Node* YamlFile::find(const std::vector<Node>& nodes, std::string_view key)
	{
		auto it = std::ranges::find_if(nodes, [&](const Node& n)
		    { return n.key == key; });
		return it != nodes.end() ? &*it : nullptr;
	}

	YamlFile::Node* YamlFile::find(std::vector<Node>& nodes, std::string_view key)
	{
		auto it = std::ranges::find_if(nodes, [&](const Node& n)
		    { return n.key == key; });
		return it != nodes.end() ? &*it : nullptr;
	}

	const YamlFile::Node* YamlFile::find(Path path) const
	{
		const std::vector<Node>* nodes = &mRoot;
		const Node* node = nullptr;
		for (std::string_view key : path)
		{
			if (node != nullptr && !node->isMap)
				return nullptr;
			node = find(*nodes, key);
			if (node == nullptr)
				return nullptr;
			nodes = &node->children;
		}
		return node;
	}

	// Follow path, adding the maps it names. A scalar where a map is needed becomes a map,
	// since the launcher's option is more specific than the value already in the file.
	YamlFile::Node& YamlFile::getOrAdd(Path path)
	{
		std::vector<Node>* nodes = &mRoot;
		Node* node = nullptr;
		for (std::string_view key : path)
		{
			if (node != nullptr && !node->isMap)
			{
				node->isMap = true;
				node->scalar.clear();
				node->kept.clear();
			}
			node = find(*nodes, key);
			if (node == nullptr)
			{
				nodes->push_back(Node{});
				node = &nodes->back();
				node->key = std::string(key);
			}
			nodes = &node->children;
		}
		return *node;
	}

	std::optional<std::string> YamlFile::get(Path path) const
	{
		const Node* node = find(path);
		if (node == nullptr || node->isMap || !node->kept.empty())
			return std::nullopt;
		return yaml::unquote(node->scalar);
	}

	std::vector<std::string> YamlFile::keys(Path path) const
	{
		const std::vector<Node>* nodes = &mRoot;
		if (path.size() > 0)
		{
			const Node* node = find(path);
			if (node == nullptr || !node->isMap)
				return {};
			nodes = &node->children;
		}

		std::vector<std::string> out;
		for (const Node& n : *nodes)
			out.push_back(n.key);
		return out;
	}

	void YamlFile::setRaw(Path path, std::string_view raw)
	{
		Node& node = getOrAdd(path);
		node.isMap = false;
		node.children.clear();
		node.kept.clear();
		node.scalar = std::string(raw);
	}

	void YamlFile::set(Path path, std::string_view value)
	{
		setRaw(path, quote(value));
	}

	void YamlFile::addMap(Path path)
	{
		Node& node = getOrAdd(path);
		if (!node.isMap)
		{
			node.isMap = true;
			node.scalar.clear();
			node.kept.clear();
		}
	}

	void YamlFile::remove(Path path)
	{
		if (path.size() == 0)
			return;

		std::vector<Node>* nodes = &mRoot;
		auto last = path.end() - 1;
		for (auto it = path.begin(); it != last; ++it)
		{
			Node* node = find(*nodes, *it);
			if (node == nullptr || !node->isMap)
				return;
			nodes = &node->children;
		}
		std::erase_if(*nodes, [&](const Node& n)
		    { return n.key == *last; });
	}

	void YamlFile::save(const std::filesystem::path& path) const
	{
		writeFileAtomically(path, toString());
	}
}   // namespace es::launcher::util
