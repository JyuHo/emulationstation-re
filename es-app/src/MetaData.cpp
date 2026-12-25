// The fields of a game. Rust keeps them, with their paths relative to the folder of the system: C++ gives it, and
// tells GameVersions when a game changes of parent.
#include "MetaData.h"
#include "GameVersions.h"
#include "MetaDataInternal.h"

#include "Paths.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"

#include <cstdlib>
#include <string>

using Utils::RustText::view;

MetaDataDetail::Folder::Folder(const std::string* folder)
{
	if (folder != nullptr)
		mText = view(*folder);
}

MetaDataList::MetaDataList(MetaDataListType type)
    : mFields(es_metadata_new(), es_metadata_close), mType(type)
{
}

MetaDataList::MetaDataList(const MetaDataList& other)
    : MetaDataList(other.mType)
{
	*this = other;
}

MetaDataList& MetaDataList::operator=(const MetaDataList& other)
{
	if (this != &other)
	{
		es_metadata_copy(mFields.get(), other.mFields.get());
		mSystemFolder = other.mSystemFolder;
		mType = other.mType;
	}
	return *this;
}

void MetaDataList::set(MetaDataId id, const std::string& value)
{
	const MetaDataDetail::Folder folder(mSystemFolder);
	const bool changed = es_metadata_set(mFields.get(), id, view(value), folder.get(), view(Paths::getHomePath()));
	if (changed && id == MetaDataId::ParentGame)
		GameVersions::invalidate();
}

std::string MetaDataList::get(MetaDataId id, bool resolveRelativePaths) const
{
	const std::string value = Utils::RustText::text(es_metadata_get(mFields.get(), id));
	if (resolveRelativePaths && mSystemFolder != nullptr && getType(id) == MD_PATH && !value.empty())
		return Utils::FileSystem::resolveRelativePath(value, *mSystemFolder, true);

	return value;
}

std::string MetaDataList::getName() const
{
	return get(MetaDataId::Name);
}

void MetaDataList::set(const std::string& key, const std::string& value)
{
	if (exists(key))
		set(getId(key), value);
}

std::string MetaDataList::get(const std::string& key, bool resolveRelativePaths) const
{
	return exists(key) ? get(getId(key), resolveRelativePaths) : "";
}

int MetaDataList::getInt(MetaDataId id) const
{
	return atoi(get(id).c_str());
}

float MetaDataList::getFloat(MetaDataId id) const
{
	return Utils::String::toFloat(get(id));
}

bool MetaDataList::wasChanged() const
{
	return es_metadata_was_changed(mFields.get());
}

void MetaDataList::resetChangedFlag()
{
	es_metadata_set_changed(mFields.get(), false);
}

void MetaDataList::setDirty()
{
	es_metadata_set_changed(mFields.get(), true);
}

std::string MetaDataList::getRelativeRootPath() const
{
	return mSystemFolder != nullptr ? *mSystemFolder : "";
}

void MetaDataList::setScrapeDate(const std::string& scraper)
{
	es_metadata_set_scraped(mFields.get(), view(scraper), Utils::Time::now());
}

time_t MetaDataList::getScrapeDate(const std::string& scraper) const
{
	return es_metadata_scraped(mFields.get(), view(scraper));
}
