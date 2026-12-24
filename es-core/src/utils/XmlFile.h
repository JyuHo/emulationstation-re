#pragma once
#ifndef ES_CORE_UTILS_XML_FILE_H
#define ES_CORE_UTILS_XML_FILE_H

#include "utils/FileSystemUtil.h"

#include <pugixml/src/pugixml.hpp>

#include <string>

namespace Utils
{
	namespace FileSystem
	{
		// As xml_document::save_file, but the old file stays whole if the new one cannot be written
		inline bool replaceXml(const std::string& path, const pugi::xml_document& document, FileKind kind = FileKind::Usual)
		{
			struct Writer : pugi::xml_writer
			{
				std::string text;
				void write(const void* data, size_t size) override
				{
					text.append(static_cast<const char*>(data), size);
				}
			};

			Writer writer;
			document.save(writer);
			return replaceFile(path, writer.text, kind);
		}
	}   // namespace FileSystem
}   // namespace Utils

#endif   // ES_CORE_UTILS_XML_FILE_H
