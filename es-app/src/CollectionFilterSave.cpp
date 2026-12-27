// The file of a dynamic collection is written.
#include "FileFilterIndex.h"

#include "Genres.h"
#include "Log.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/XmlDocument.h"

using Utils::RustText::view;

bool CollectionFilter::save() const
{
	const auto genreName = [](EsText id, void* out, EsAppend append)
	{
		const std::string name = Genres::genreStringFromIds({ Utils::RustText::text(id) });
		append(out, view(name).data, name.size());
	};

	Utils::Xml::Document doc;
	Utils::Xml::Node root = doc.root().appendChild("filter");
	root.addAttribute("name", mName);
	es_filters_save(mFilters.get(), root.document(), root.index(), genreName);

	const bool isSaved = doc.save(mPath);
	if (!isSaved)
		LOG(LogError) << "Error saving CollectionFilter to \"" << mPath << "\" !";
	return isSaved;
}
