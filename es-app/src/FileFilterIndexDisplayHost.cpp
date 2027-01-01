// The host that gives the localized filter labels and genres to the filter summary of Rust.
#include "FileFilterIndexDisplayHost.h"

#include "FileFilterIndex.h"
#include "Genres.h"
#include "LocaleES.h"
#include "es_rust_app_custom_filters.h"
#include "es_rust_filter_menu.h"
#include "utils/RustText.h"

namespace
{
	void appendText(const std::string& text, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	bool genreName(void*, EsText id, void* out, EsAppend append)
	{
		GameGenre* genre = Genres::getGameGenre(Utils::RustText::text(id));
		if (genre == nullptr)
			return false;

		appendText(genre->getLocalizedName(), out, append);
		return true;
	}
}   // namespace

std::string filterDisplayLabel(const EsFilters* filters, bool includeText)
{
	const std::vector<FilterDataDecl> decls = FileFilterIndex::getFilterDataDecls(EsFilterMode::Full);
	std::vector<EsFilterDisplayDecl> views;
	views.reserve(decls.size());
	for (const FilterDataDecl& decl : decls)
		views.push_back({ static_cast<int32_t>(decl.type), Utils::RustText::view(decl.menuLabel) });

	std::string label;
	es_filters_display_label(filters, includeText, Utils::RustText::view(_("SEARCH")), views.data(), views.size(), nullptr, genreName, &label, Utils::RustText::append);
	return label;
}
