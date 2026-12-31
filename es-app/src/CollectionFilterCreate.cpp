// New dynamic collections, next to the other collections of the user.
#include "FileFilterIndex.h"

#include "CollectionSystemManager.h"
#include "SystemData.h"
#include "es_rust_collection_systems.h"
#include "utils/RustText.h"

// The file is written at once, so that it exists before the list adds games to it
bool CollectionFilter::create(const std::string& name)
{
	mName = name;
	mPath = getCollectionsFolder() + "/" + mName + ".xcc";
	return save();
}

// Starts from the search of a system, and only shows its games. A collection has those of all the systems
bool CollectionFilter::createFromSystem(const std::string& name, SystemData* system)
{
	const FileFilterIndex* filter = system->getFilterIndex();
	if (filter == nullptr)
		return false;

	resetSystemFilter();
	if (es_collection_selects_system(Utils::RustText::view(system->getName()), system->isCollection(), system->isGameSystem()))
		setSystemSelected(system->getName(), true);

	resetIndex();
	setTextFilter(filter->getTextFilter());
	importIndex(filter);
	return create(name);
}
