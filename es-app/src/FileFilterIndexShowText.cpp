#include "FileFilterIndex.h"

#include "FileData.h"
#include "SystemConf.h"
#include "utils/RustText.h"

// The rules are in Rust: rust/es-utils/src/search.rs.

void FileFilterIndex::setTextFilter(const std::string& text, bool useRelevancy)
{
	mTextFilter = text;
	mUseRelevency = useRelevancy;
}

int FileFilterIndex::getTextScore(FileData* game)
{
	using Utils::RustText::view;

	if (mTextFilter.empty())
		return 0;

	const std::string name = game->getSourceFileData()->getName();
	if (mUseRelevency)
		return es_search_relevance(view(name), view(mTextFilter));

	const std::string language = SystemConf::getInstance()->get("system.language");
	return es_search_filter(view(name), view(mTextFilter), language == "zh_CN" || language == "zh_TW");
}
