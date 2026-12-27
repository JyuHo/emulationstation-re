// The filters that the user can choose, in the order of the menu
#include "FileFilterIndex.h"

#include "LocaleES.h"
#include "es_rust_filter_menu.h"
#include "utils/RustText.h"

std::vector<FilterDataDecl> FileFilterIndex::getFilterDataDecls(EsFilterMode mode)
{
	std::vector<FilterDataDecl> decls;
	es_filter_menu(mode, &decls, [](void* decls, int32_t filter, EsRowLabel label)
	    { static_cast<std::vector<FilterDataDecl>*>(decls)->push_back({ static_cast<FilterIndexType>(filter), _(Utils::RustText::text(label.text).c_str()) }); });
	return decls;
}
