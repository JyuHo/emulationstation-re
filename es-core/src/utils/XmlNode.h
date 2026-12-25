#pragma once
#ifndef ES_CORE_UTILS_XML_NODE_H
#define ES_CORE_UTILS_XML_NODE_H

// The elements of the XML documents of Rust: see XmlDocument.h.
//
// To go through the elements of another:
//   for (const auto& game : list.children("game"))
// or, without a list and whatever their names are:
//   for (Node node = list.firstChild(); node; node = node.next())

#include "es_rust_xml.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace Utils
{
	namespace Xml
	{
		// An element of a document, that must outlive it. Reading from no element gives nothing, and changing it
		// does nothing
		class Node
		{
		  public:
			Node() = default;
			Node(EsXml* document, uint32_t index);

			// Whether there is an element
			explicit operator bool() const;

			// The name between < and >
			std::string name() const;

			// The first text in the element
			std::string text() const;

			// The number that this text starts with, or 0
			int integerText() const;

			// Replaces it, or adds one
			void setText(const std::string& text);

			// Whether there is one, even empty
			bool hasAttribute(const std::string& name) const;

			// Empty if there is none
			std::string attribute(const std::string& name) const;

			// The number that it starts with, or 0
			int integerAttribute(const std::string& name) const;
			long long longAttribute(const std::string& name) const;

			// Whether it starts with 1, t, T, y or Y, as in "true"
			bool booleanAttribute(const std::string& name) const;

			// All the names and their values, in the order of the file
			std::vector<std::pair<std::string, std::string>> attributes() const;

			// Adds it after the others, even if there is one with this name
			void addAttribute(const std::string& name, const std::string& value);

			// Changes the first one with this name, or adds it
			void setAttribute(const std::string& name, const std::string& value);

			// The elements only: the texts between them are left out
			Node firstChild() const;

			// The one after this one, in the same element
			Node next() const;

			// The one that contains it: none for the first element of the document
			Node parent() const;

			// Whether what comes first in it is an element, and not a text
			bool startsWithElement() const;

			// The first one with this name
			Node child(const std::string& name) const;

			// All those with this name
			std::vector<Node> children(const std::string& name) const;

			// Adds an element at the end of this one, or at its start
			Node appendChild(const std::string& name);
			Node prependChild(const std::string& name);

			// Adds a copy of an element of another document, with all it contains
			Node appendCopy(const Node& node);

			// Adds a comment at the start
			void prependComment(const std::string& text);

			// Takes it out of the document. Its copies must not be used any more
			void remove();

			// For the functions of es_rust.h: null when there is no element
			EsXml* document() const
			{
				return mDocument;
			}

			uint32_t index() const
			{
				return mIndex;
			}

		  private:
			// The same document with another element: 0 is none
			Node at(uint32_t index) const;

			// False if there is none
			bool find(const std::string& name, EsText& value) const;

			EsXml* mDocument = nullptr;
			uint32_t mIndex = 0;
		};
	}   // namespace Xml
}   // namespace Utils

#endif   // ES_CORE_UTILS_XML_NODE_H
