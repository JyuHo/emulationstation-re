// The elements of the XML documents of Rust. An element is a number in its document: the null document pointer of
// a Node is what makes it "no element", because 0 is the document itself.
#include "utils/XmlNode.h"

#include "utils/RustText.h"

using Utils::RustText::view;

namespace Utils
{
	namespace Xml
	{
		Node::Node(EsXml* document, uint32_t index)
		    : mDocument(document), mIndex(index)
		{
		}

		Node::operator bool() const
		{
			return mDocument != nullptr;
		}

		Node Node::at(uint32_t index) const
		{
			return index == 0 ? Node() : Node(mDocument, index);
		}

		bool Node::find(const std::string& name, EsText& value) const
		{
			return mDocument && es_xml_attribute(mDocument, mIndex, view(name), &value);
		}

		// Reading

		std::string Node::name() const
		{
			return mDocument ? RustText::text(es_xml_name(mDocument, mIndex)) : "";
		}

		std::string Node::text() const
		{
			return mDocument ? RustText::text(es_xml_text(mDocument, mIndex)) : "";
		}

		int Node::integerText() const
		{
			return mDocument ? es_xml_to_integer(es_xml_text(mDocument, mIndex)) : 0;
		}

		bool Node::hasAttribute(const std::string& name) const
		{
			EsText value{};
			return find(name, value);
		}

		std::string Node::attribute(const std::string& name) const
		{
			EsText value{};
			return find(name, value) ? RustText::text(value) : "";
		}

		int Node::integerAttribute(const std::string& name) const
		{
			EsText value{};
			return find(name, value) ? es_xml_to_integer(value) : 0;
		}

		long long Node::longAttribute(const std::string& name) const
		{
			EsText value{};
			return find(name, value) ? es_xml_to_long(value) : 0;
		}

		bool Node::booleanAttribute(const std::string& name) const
		{
			const std::string value = attribute(name);
			return !value.empty() && std::string("1tTyY").find(value.front()) != std::string::npos;
		}

		std::vector<std::pair<std::string, std::string>> Node::attributes() const
		{
			std::vector<std::pair<std::string, std::string>> list;
			EsText name{};
			EsText value{};
			for (size_t i = 0; mDocument && es_xml_attribute_at(mDocument, mIndex, i, &name, &value); ++i)
				list.emplace_back(RustText::text(name), RustText::text(value));
			return list;
		}

		Node Node::firstChild() const
		{
			return mDocument ? at(es_xml_first_child(mDocument, mIndex)) : Node();
		}

		Node Node::next() const
		{
			return mDocument ? at(es_xml_next(mDocument, mIndex)) : Node();
		}

		Node Node::parent() const
		{
			return mDocument ? at(es_xml_parent(mDocument, mIndex)) : Node();
		}

		bool Node::startsWithElement() const
		{
			return mDocument && es_xml_starts_with_element(mDocument, mIndex);
		}

		Node Node::child(const std::string& name) const
		{
			return mDocument ? at(es_xml_child(mDocument, mIndex, view(name))) : Node();
		}

		std::vector<Node> Node::children(const std::string& name) const
		{
			std::vector<Node> list;
			for (Node node = child(name); node; node = node.next())
				if (node.name() == name)
					list.push_back(node);
			return list;
		}

		// Changing

		void Node::setText(const std::string& text)
		{
			if (mDocument)
				es_xml_set_text(mDocument, mIndex, view(text));
		}

		void Node::addAttribute(const std::string& name, const std::string& value)
		{
			if (mDocument)
				es_xml_add_attribute(mDocument, mIndex, view(name), view(value));
		}

		void Node::setAttribute(const std::string& name, const std::string& value)
		{
			if (mDocument)
				es_xml_set_attribute(mDocument, mIndex, view(name), view(value));
		}

		void Node::prependComment(const std::string& text)
		{
			if (mDocument)
				es_xml_prepend_comment(mDocument, mIndex, view(text));
		}

		Node Node::appendChild(const std::string& name)
		{
			return mDocument ? at(es_xml_append(mDocument, mIndex, view(name))) : Node();
		}

		Node Node::prependChild(const std::string& name)
		{
			return mDocument ? at(es_xml_prepend(mDocument, mIndex, view(name))) : Node();
		}

		Node Node::appendCopy(const Node& node)
		{
			return mDocument && node.mDocument ? at(es_xml_append_copy(mDocument, mIndex, node.mDocument, node.mIndex)) : Node();
		}

		void Node::remove()
		{
			if (mDocument)
				es_xml_remove(mDocument, mIndex);
			*this = Node();
		}
	}   // namespace Xml
}   // namespace Utils
