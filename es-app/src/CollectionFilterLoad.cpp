// The file of a dynamic collection is read.
#include "FileFilterIndex.h"

#include "Genres.h"
#include "Log.h"
#include "es_rust.h"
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

	mName = root.hasAttribute("name") ? root.attribute("name") : Utils::FileSystem::getStem(file);
	es_filters_load(mFilters.get(), root.document(), root.index(), Genres::names());
	return true;
}
