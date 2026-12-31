// The file of a dynamic collection is read.
#include "FileFilterIndex.h"

#include "Genres.h"
#include "Log.h"
#include "es_rust_collection_systems.h"
#include "utils/RustText.h"
#include "utils/FileSystemUtil.h"
#include "utils/XmlDocument.h"

bool CollectionFilter::load(const std::string& file)
{
	if (!Utils::FileSystem::exists(file))
		return false;

	es_filters_clear(mFilters.get());
	mPath = file;

	Utils::Xml::Document doc;
	std::string error;
	if (!doc.read(file, error))
	{
		LOG(LogError) << "Could not parse filter collection !";
		LOG(LogError) << error;
		return false;
	}

	const Utils::Xml::Node root = doc.root().child("filter");
	if (!root)
	{
		LOG(LogError) << "filter collection is missing the <filter> tag!";
		return false;
	}

	const bool hasName = root.hasAttribute("name");
	const std::string attribute = hasName ? root.attribute("name") : std::string();
	es_collection_filter_name(hasName, Utils::RustText::view(attribute), Utils::RustText::view(file), &mName, Utils::RustText::append);
	es_filters_load(mFilters.get(), root.document(), root.index(), Genres::names());
	return true;
}
