// XML side of the metadata list: a <game> node is read into the list, unknown tags and attributes
// are preserved, and the list is written back with relative paths and the scrape dates. The
// <scrap> entries keep one date per scraper, keyed by its stable numeric id.
#include "MetaData.h"
#include "MetaDataInternal.h"

#include "FileData.h"
#include "Log.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <pugixml/src/pugixml.hpp>

#include <string>
#include <tuple>
#include <vector>

void MetaDataList::loadFromXML(MetaDataListType type, pugi::xml_node& node, SystemData* system)
{
	mType = type;
	mRelativeTo = system;

	mUnKnownElements.clear();
	mScrapeDates.clear();

	std::string value;
	std::string relativeTo = mRelativeTo->getStartPath();

	bool preloadMedias = Settings::PreloadMedias();
	if (preloadMedias && Settings::ParseGamelistOnly())
		preloadMedias = false;

	for (pugi::xml_node xelement : node.children())
	{
		std::string name = xelement.name();

		if (name == "scrap")
		{
			if (xelement.attribute("name") && xelement.attribute("date"))
			{
				int scraperId = MetaDataDetail::scraperId(xelement.attribute("name").value());
				if (scraperId < 0)
					continue;

				Utils::Time::DateTime dateTime(xelement.attribute("date").value());
				if (!dateTime.isValid())
					continue;

				mScrapeDates[scraperId] = dateTime;
			}

			continue;
		}

		if (!MetaDataDetail::isKnownKey(name))
		{
			if (name == "hash" || name == "path")
				continue;

			value = xelement.text().get();
			if (!value.empty())
				mUnKnownElements.emplace_back(name, value, true);

			continue;
		}

		const MetaDataDecl& mdd = getMDD()[MetaDataDetail::indexOf(getId(name))];
		if (mdd.isAttribute)
			continue;

		value = xelement.text().get();

		if (mdd.id == MetaDataId::Name)
		{
			mName = value;
			continue;
		}

		if (mdd.id == MetaDataId::GenreIds)
			continue;

		if (value == mdd.defaultValue)
			continue;

		if (mdd.type == MD_BOOL)
			value = Utils::String::toLower(value);

		if (preloadMedias && mdd.type == MD_PATH && (mdd.id == MetaDataId::Image || mdd.id == MetaDataId::Thumbnail || mdd.id == MetaDataId::Marquee || mdd.id == MetaDataId::Video) &&
		    !Utils::FileSystem::exists(Utils::FileSystem::resolveRelativePath(value, relativeTo, true)))
			continue;

		set(mdd.id, value);
	}

	for (pugi::xml_attribute xattr : node.attributes())
	{
		std::string name = xattr.name();
		if (!MetaDataDetail::isKnownKey(name))
		{
			value = xattr.value();
			if (!value.empty())
				mUnKnownElements.emplace_back(name, value, false);

			continue;
		}

		const MetaDataDecl& mdd = getMDD()[MetaDataDetail::indexOf(getId(name))];
		if (!mdd.isAttribute)
			continue;

		value = xattr.value();

		if (value == mdd.defaultValue)
			continue;

		if (mdd.type == MD_BOOL)
			value = Utils::String::toLower(value);

		if (mdd.id == MetaDataId::Name)
			mName = value;
		else
			set(mdd.id, value);
	}
}

// Add migration for alternative formats & old tags
void MetaDataList::migrate(FileData* file, pugi::xml_node& node)
{
	if (get(MetaDataId::Crc32).empty())
	{
		pugi::xml_node xelement = node.child("hash");
		if (xelement)
			set(MetaDataId::Crc32, xelement.text().get());
	}
}

void MetaDataList::appendToXML(pugi::xml_node& parent, bool ignoreDefaults, const std::string& relativeTo, bool fullPaths) const
{
	const std::vector<MetaDataDecl>& mdd = getMDD();

	for (auto mddIter = mdd.cbegin(); mddIter != mdd.cend(); mddIter++)
	{
		if (mddIter->id == 0)
		{
			parent.append_child("name").text().set(mName.c_str());
			continue;
		}

		// Don't save GenreIds
		if (mddIter->id == MetaDataId::GenreIds)
			continue;

		auto idx = mIndices[mddIter->id];
		if (idx >= 0)
		{
			// we have this value!
			// if it's just the default (and we ignore defaults), don't write it
			if (ignoreDefaults && mValues[idx] == mddIter->defaultValue)
				continue;

			// try and make paths relative if we can
			std::string value = mValues[idx];
			if (mddIter->type == MD_PATH)
			{
				if (fullPaths && mRelativeTo != nullptr)
					value = Utils::FileSystem::resolveRelativePath(value, mRelativeTo->getStartPath(), true);
				else
					value = Utils::FileSystem::createRelativePath(value, relativeTo, true);
			}

			if (mddIter->isAttribute)
				parent.append_attribute(mddIter->key.c_str()).set_value(value.c_str());
			else
				parent.append_child(mddIter->key.c_str()).text().set(value.c_str());
		}
	}

	for (std::tuple<std::string, std::string, bool> element : mUnKnownElements)
	{
		bool isElement = std::get<2>(element);
		if (isElement)
			parent.append_child(std::get<0>(element).c_str()).text().set(std::get<1>(element).c_str());
		else
			parent.append_attribute(std::get<0>(element).c_str()).set_value(std::get<1>(element).c_str());
	}

	if (mScrapeDates.size() > 0)
	{
		for (const auto& scrapeDate : mScrapeDates)
		{
			std::string name = MetaDataDetail::scraperName(scrapeDate.first);

			if (!name.empty())
			{
				auto scraper = parent.append_child("scrap");
				scraper.append_attribute("name").set_value(name.c_str());
				scraper.append_attribute("date").set_value(scrapeDate.second.getIsoString().c_str());
			}
		}
	}
}

void MetaDataList::setScrapeDate(const std::string& scraper)
{
	int id = MetaDataDetail::scraperId(scraper);
	if (id < 0)
		return;

	mScrapeDates[id] = Utils::Time::DateTime::now();
	mWasChanged = true;
}

Utils::Time::DateTime* MetaDataList::getScrapeDate(const std::string& scraper)
{
	int id = MetaDataDetail::scraperId(scraper);
	if (id >= 0)
	{
		auto itd = mScrapeDates.find(id);
		if (itd != mScrapeDates.cend())
			return &itd->second;
	}

	return nullptr;
}
