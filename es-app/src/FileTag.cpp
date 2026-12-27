#include "FileTag.h"

#include "es_rust_filter_menu.h"
#include "utils/RustText.h"

std::vector<FileTag> FileTag::Values()
{
	std::vector<FileTag> tags;
	es_tags(&tags, [](void* tags, EsText name, EsText sign)
	    { static_cast<std::vector<FileTag>*>(tags)->push_back({ Utils::RustText::text(name), Utils::RustText::text(sign) }); });
	return tags;
}

std::vector<std::string> FileTag::getDisplayIcons(const std::string& names)
{
	std::vector<std::string> signs;
	es_tag_signs(Utils::RustText::view(names), &signs, [](void* signs, EsText sign)
	    { Utils::RustText::addItem(signs, sign.data, sign.length); });
	return signs;
}
