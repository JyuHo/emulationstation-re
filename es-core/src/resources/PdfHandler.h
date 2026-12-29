#pragma once
#ifndef ES_CORE_RESOURCES_PDF_HANDLER_H
#define ES_CORE_RESOURCES_PDF_HANDLER_H

#include <string>

// Makes pictures of the pages of a PDF.
class IPdfHandler
{
  public:
	static IPdfHandler* instance;   // null: they are not read

	virtual std::string extractPdfPage(const std::string& fileName, int page, int dpi) = 0;   // the picture of the page, empty if it cannot be read
};

#endif   // ES_CORE_RESOURCES_PDF_HANDLER_H
