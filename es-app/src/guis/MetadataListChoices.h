#pragma once
#ifndef ES_APP_GUIS_METADATA_LIST_CHOICES_H
#define ES_APP_GUIS_METADATA_LIST_CHOICES_H

#include "es_rust_ui_final_guards.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <string>
#include <vector>

// The choices of a list of names (genres or tags) of the page of the metadata, and the values that are not known.
// The labels are already translated and the identifiers are the ones of the genres or of the tags.
struct MetadataListChoice
{
	std::string label;
	std::string id;
	bool isChild;
};

// Fills the choices of a list from its value: Rust chooses the known ones and keeps the unknown names in order
template <typename List>
std::vector<std::string> fillMetadataList(List& list, const std::vector<MetadataListChoice>& choices, const std::string& value)
{
	std::vector<std::string> ids, unknown;
	ids.reserve(choices.size());
	for (const auto& choice : choices)
		ids.push_back(choice.id);

	struct Page
	{
		List* list;
		const std::vector<MetadataListChoice>* choices;
		std::vector<std::string>* unknown;
	} page = { &list, &choices, &unknown };

	const auto idViews = Utils::RustText::views(ids);
	list.clear();
	es_metadata_list_choices(Utils::RustText::view(value), { idViews.data(), idViews.size() }, &page, [](void* out, size_t index, bool chosen)
	    {
		    const Page& page = *static_cast<Page*>(out);
		    const MetadataListChoice& choice = (*page.choices)[index];
		    page.list->add(choice.label, choice.id, chosen, false, choice.isChild); }, [](void* out, EsText name)
	    { static_cast<Page*>(out)->unknown->push_back(Utils::RustText::text(name)); });
	return unknown;
}

#endif   // ES_APP_GUIS_METADATA_LIST_CHOICES_H
