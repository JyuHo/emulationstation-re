// Value storage of the metadata list: the values are kept in declaration order with an index per
// id, so a missing value falls back to the default of its declaration. Paths are stored relative to
// the system start path when the list belongs to a system.
#include "MetaData.h"
#include "GameVersions.h"
#include "MetaDataInternal.h"

#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <cstring>
#include <string>

MetaDataList::MetaDataList(MetaDataListType type) : mType(type), mWasChanged(false), mRelativeTo(nullptr)
{
	memset(mIndices, -1, sizeof(mIndices));
}

void MetaDataList::set(MetaDataId id, const std::string& value)
{
	if (id == MetaDataId::Name)
	{
		if (mName == value)
			return;

		mName = value;
		mWasChanged = true;
		return;
	}

	auto idx = mIndices[id];
	if (idx >= 0 && mValues[idx] == value)
		return;

	if (id == MetaDataId::ParentGame)
		GameVersions::invalidate();

#define IS_TRIMCHAR(c) (c == ' ' || c == '\t' || c == '\r' || c == '\n')

	if (MetaDataDetail::valueType(id) == MD_PATH && mRelativeTo != nullptr)
	{
		if (idx < 0)
		{
			if (value.size())
			{
				mIndices[id] = (int8_t)mValues.size();
				mValues.push_back(value[0] == '.' && value[1] == '/' ? value : Utils::FileSystem::createRelativePath(value, mRelativeTo->getStartPath(), true));
			}
		}
		else
			mValues[idx] = value[0] == '.' && value[1] == '/' ? value : Utils::FileSystem::createRelativePath(value, mRelativeTo->getStartPath(), true);
	}
	else
	{
		if (idx < 0)
		{
			if (value.size())
			{
				mIndices[id] = (int8_t)mValues.size();
				mValues.push_back(value.size() && IS_TRIMCHAR(value[0]) && IS_TRIMCHAR(value.back()) ? Utils::String::trim(value) : value);
			}
		}
		else
			mValues[idx] = value.size() && IS_TRIMCHAR(value[0]) && IS_TRIMCHAR(value.back()) ? Utils::String::trim(value) : value;
	}

	mWasChanged = true;
}

const std::string MetaDataList::get(MetaDataId id, bool resolveRelativePaths) const
{
	if (id == MetaDataId::Name)
		return mName;

	auto idx = mIndices[id];
	if (idx >= 0)
	{

		if (resolveRelativePaths && MetaDataDetail::valueType(id) == MD_PATH && mRelativeTo != nullptr)
			return Utils::FileSystem::resolveRelativePath(mValues[idx]/*it->second*/, mRelativeTo->getStartPath(), true);

		return mValues[idx];
	}

	return MetaDataDetail::defaultValue(id);
}

void MetaDataList::set(const std::string& key, const std::string& value)
{
	if (!MetaDataDetail::isKnownKey(key))
		return;

	set(getId(key), value);
}

bool MetaDataList::exists(const std::string& key) const
{
	return MetaDataDetail::isKnownKey(key);
}

const std::string MetaDataList::get(const std::string& key, bool resolveRelativePaths) const
{
	if (!MetaDataDetail::isKnownKey(key))
		return "";

	return get(getId(key), resolveRelativePaths);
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
	return mWasChanged;
}

void MetaDataList::resetChangedFlag()
{
	mWasChanged = false;
}

std::string MetaDataList::getRelativeRootPath()
{
	if (mRelativeTo)
		return mRelativeTo->getStartPath();

	return "";
}
