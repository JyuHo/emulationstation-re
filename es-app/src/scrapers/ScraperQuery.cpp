#include "scrapers/ScraperQuery.h"

#include "FileData.h"
#include "SystemData.h"
#include "scrapers/Scraper.h"
#include "scrapers/ScraperGameFile.h"
#include "utils/RustText.h"

using Utils::RustText::view;

ScraperQuery::ScraperQuery(const ScraperSearchParams& params)
    : mPlatforms(params.system->getPlatformIds().cbegin(), params.system->getPlatformIds().cend()), mTyped(params.nameOverride), mPath(params.game->getPath()), mDisplayName(params.game->getDisplayName()), mName(params.game->getName()), mStoredName(params.game->getMetadata(MetaDataId::Name)), mMd5(params.game->getMetadata(MetaDataId::Md5)), mCrc(params.game->getMetadata(MetaDataId::Crc32)), mQuery{
	      params.isManualScrape,
	      view(mTyped),
	      view(mPath),
	      view(mDisplayName),
	      view(mName),
	      view(mStoredName),
	      view(mMd5),
	      view(mCrc),
	      { mPlatforms.data(), mPlatforms.size() },
	      ScraperGameFile::of(params.game),
      }
{
}
