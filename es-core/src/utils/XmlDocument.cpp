// Calls the XML documents of Rust. Their elements are in XmlNode.cpp.
#include "utils/XmlDocument.h"

#include "utils/RustText.h"

using Utils::RustText::view;

namespace Utils
{
	namespace Xml
	{
		bool Document::read(const std::string& path, std::string& error, bool keepsComments)
		{
			return es_xml_read(mDocument.get(), view(path), keepsComments, &error, RustText::append);
		}

		bool Document::parse(const std::string& text, std::string& error)
		{
			return es_xml_parse(mDocument.get(), view(text), false, &error, RustText::append);
		}

		bool Document::save(const std::string& path, bool isTemporary, const std::string& indentation) const
		{
			return es_xml_save(mDocument.get(), view(path), isTemporary, view(indentation));
		}

		Node Document::root() const
		{
			return Node(mDocument.get(), 0);
		}
	}   // namespace Xml
}   // namespace Utils
