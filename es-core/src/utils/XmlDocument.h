#pragma once
#ifndef ES_CORE_UTILS_XML_DOCUMENT_H
#define ES_CORE_UTILS_XML_DOCUMENT_H

// XML documents that can be changed. They are in Rust: rust/es-utils/src/xml_tree.rs.

#include "utils/XmlNode.h"

#include <memory>
#include <string>

namespace Utils
{
	namespace Xml
	{
		class Document
		{
		  public:
			// If it fails, the document has what comes before the error. The comments are only useful to save them
			bool read(const std::string& path, std::string& error, bool keepsComments = false);

			// The text is in UTF-8
			bool parse(const std::string& text, std::string& error);

			// The old file stays whole until the new one is complete. A temporary one can be lost if the power goes off
			bool save(const std::string& path, bool isTemporary = false, const std::string& indentation = "\t") const;

			// What contains the first element
			Node root() const;

		  private:
			std::unique_ptr<EsXml, void (*)(EsXml*)> mDocument{ es_xml_new(), es_xml_close };
		};
	}   // namespace Xml
}   // namespace Utils

#endif   // ES_CORE_UTILS_XML_DOCUMENT_H
