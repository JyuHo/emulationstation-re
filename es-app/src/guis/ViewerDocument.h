#pragma once
#ifndef ES_APP_GUIS_VIEWER_DOCUMENT_H
#define ES_APP_GUIS_VIEWER_DOCUMENT_H

#include <cstddef>
#include <functional>
#include <string>

// A PDF or a comic book. Its pages are pictures of the temporary folder of the documents: they take time to make,
// and any thread can ask for them. A picture that cannot be made is an empty path.
struct ViewerDocument
{
	size_t pageCount = 0;
	std::function<std::string(size_t place)> page;
	std::function<std::string(size_t place)> largePage;   // to zoom, null if the page is as large already

	static ViewerDocument open(const std::string& path, bool isComic);
};

#endif   // ES_APP_GUIS_VIEWER_DOCUMENT_H
