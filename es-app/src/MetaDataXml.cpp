// Reading the fields of a game in gamelist.xml, and writing them: Rust does it, with what it needs of the disk and of
// the time zone.
#include "MetaData.h"
#include "GameVersions.h"
#include "MetaDataInternal.h"

#include "Paths.h"
#include "Settings.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/TimeUtil.h"
#include "utils/XmlDocument.h"

#include <string>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void resolve(EsText path, EsText folder, void* out, EsAppend append)
	{
		const std::string whole = Utils::FileSystem::resolveRelativePath(text(path), text(folder), true);
		append(out, view(whole).data, whole.size());
	}

	bool exists(EsText path)
	{
		return Utils::FileSystem::exists(text(path));
	}

	int64_t readTime(EsText date)
	{
		return Utils::Time::DateTime(text(date)).getTime();
	}

	void writeDate(int64_t time, void* out, EsAppend append)
	{
		const std::string date = Utils::Time::timeToString(time);
		append(out, view(date).data, date.size());
	}
}   // namespace

EsMetadataHost MetaDataDetail::host()
{
	return { view(Paths::getHomePath()), resolve, exists, readTime, writeDate };
}

void MetaDataList::loadFromXML(MetaDataListType type, const Utils::Xml::Node& node, const std::string& systemFolder)
{
	mType = type;
	mSystemFolder = &systemFolder;

	const bool checksMedias = Settings::PreloadMedias() && !Settings::ParseGamelistOnly();
	const EsMetadataHost host = MetaDataDetail::host();
	if (es_metadata_load(mFields.get(), node.document(), node.index(), view(systemFolder), checksMedias, &host))
		GameVersions::invalidate();
}

void MetaDataList::appendToXML(Utils::Xml::Node& parent, bool ignoreDefaults, const std::string& relativeTo, bool fullPaths) const
{
	const MetaDataDetail::Folder wholeFrom(fullPaths ? mSystemFolder : nullptr);
	const EsMetadataHost host = MetaDataDetail::host();
	es_metadata_save(mFields.get(), parent.document(), parent.index(), !ignoreDefaults, view(relativeTo), wholeFrom.get(), &host);
}
