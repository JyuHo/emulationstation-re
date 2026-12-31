#include "scrapers/ScraperDate.h"

#include "utils/RustText.h"
#include "utils/TimeUtil.h"

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void readDate(void*, EsText value, EsText format, void* out, EsAppend append, bool* isValid)
	{
		Utils::Time::DateTime date(Utils::Time::stringToTime(text(value), text(format)));
		*isValid = date.isValid();
		const std::string iso = date;
		append(out, view(iso).data, iso.size());
	}
}   // namespace

EsScraperDateHost scraperDateHost()
{
	return { nullptr, readDate };
}
