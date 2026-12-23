#include "romm/RommSyncInternal.h"

#include "romm/RommCatalog.h"
#include "romm/RommSync.h"

#include "utils/FileSystemUtil.h"
#include "utils/JsonDocument.h"
#include "utils/StringUtil.h"

#include <cstdio>
#include <ctime>

namespace Romm
{
	// ---------------------------------------------------------------------------
	// Dates (thread-safe, no gmtime/timegm)
	//
	// The snapshot keeps RomM timestamps as text and compares them as seconds since epoch. Two
	// small civil-date conversions avoid the process-wide timezone state of gmtime/timegm, which
	// the sync threads share with the rest of ES.
	// ---------------------------------------------------------------------------

	static long long daysFromCivil(long long y, unsigned m, unsigned d)
	{
		y -= m <= 2;
		const long long era = (y >= 0 ? y : y - 399) / 400;
		const unsigned yoe = (unsigned)(y - era * 400);
		const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
		const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
		return era * 146097 + (long long)doe - 719468;
	}

	static void civilFromDays(long long z, long long& y, unsigned& m, unsigned& d)
	{
		z += 719468;
		const long long era = (z >= 0 ? z : z - 146096) / 146097;
		const unsigned doe = (unsigned)(z - era * 146097);
		const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
		y = (long long)yoe + era * 400;
		const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
		const unsigned mp = (5 * doy + 2) / 153;
		d = doy - (153 * mp + 2) / 5 + 1;
		m = mp < 10 ? mp + 3 : mp - 9;
		y += (m <= 2);
	}

	// "2026-10-16T10:11:12[.ffffff][Z|+00:00]" -> seconds since epoch (UTC). -1 if not parsable.
	long long parseIsoUtc(const std::string& iso)
	{
		int Y, M, D, h, mi, s;
		if (iso.size() < 19 || sscanf(iso.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d", &Y, &M, &D, &h, &mi, &s) != 6)   // NOLINT(bugprone-unchecked-string-to-number-conversion): fixed width fields, checked below
			return -1;

		long long t = daysFromCivil(Y, (unsigned)M, (unsigned)D) * 86400LL + h * 3600LL + mi * 60LL + s;

		// Apply an explicit offset if any (RomM sends UTC, this is only defensive)
		auto tz = iso.find_first_of("+-", 19);
		if (tz != std::string::npos && iso.size() >= tz + 6)
		{
			int oh = 0, om = 0;
			if (sscanf(iso.c_str() + tz + 1, "%2d:%2d", &oh, &om) == 2)   // NOLINT(bugprone-unchecked-string-to-number-conversion): exactly two fields, checked
			{
				long long offset = oh * 3600LL + om * 60LL;
				t += (iso[tz] == '+') ? -offset : offset;
			}
		}

		return t;
	}

	// RomM first_release_date (milliseconds) -> ES date "YYYYMMDDTHHMMSS"
	std::string formatEsDate(long long milliseconds)
	{
		if (milliseconds <= 0)
			return "";

		long long days = (milliseconds / 1000) / 86400;
		long long y;
		unsigned m, d;
		civilFromDays(days, y, m, d);

		char buf[48];
		snprintf(buf, sizeof(buf), "%04lld%02u%02uT000000", y, m, d);
		return buf;
	}

	std::string localTimeString()
	{
		time_t now = time(nullptr);
		struct tm tmv;
#ifdef WIN32
		localtime_s(&tmv, &now);
#else
		localtime_r(&now, &tmv);
#endif
		char buf[32];
		strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tmv);
		return buf;
	}

	// ---------------------------------------------------------------------------
	// URLs and media names
	//
	// Media URLs come from RomM as resource paths or as content endpoints. They are stored in the
	// snapshot and fetched later, possibly by another process version, so what is kept must be
	// enough to rebuild a request without the server metadata.
	// ---------------------------------------------------------------------------

	// Percent-encodes what is not valid in a URL path or query (RomM sends "?ts=2026-10-14 23:49:27",
	// with a raw space, that curl rejects). Existing %XX sequences and URL delimiters are kept.
	static std::string encodeUrlChars(const std::string& url)
	{
		static const char* const hex = "0123456789ABCDEF";
		static const std::string allowed = "-._~!$&'()*+,;=:@/?%";

		std::string ret;
		ret.reserve(url.size() + 16);

		for (unsigned char c : url)
		{
			if (isalnum(c) || allowed.find((char)c) != std::string::npos)
				ret += (char)c;
			else
			{
				ret += '%';
				ret += hex[(unsigned)c >> 4u];
				ret += hex[(unsigned)c & 15u];
			}
		}

		return ret;
	}

	std::string coverPath(const std::string& coverUrl)
	{
		if (coverUrl.empty() || Utils::String::startsWith(coverUrl, "http://") || Utils::String::startsWith(coverUrl, "https://"))
			return "";   // external URLs are never fetched (the RomM token must stay on the RomM server)

		static const std::string prefix = "/assets/romm/resources";

		std::string path = coverUrl;
		if (path.find(prefix) == std::string::npos)
		{
			while (!path.empty() && path[0] == '/')
				path = path.substr(1);

			path = prefix + "/" + path;
		}
		else if (path[0] != '/')
			path = "/" + path;

		return encodeUrlChars(path);
	}

	std::string resourceKey(const std::string& url)
	{
		static const std::string prefix = "/assets/romm/resources/";

		std::string path = url.substr(0, url.find('?'));
		size_t at = path.find(prefix);
		if (at != std::string::npos)
			path = path.substr(at + prefix.size());

		size_t start = path.find_first_not_of('/');
		return start == std::string::npos ? std::string() : path.substr(start);
	}

	// Extension of a server path (before any query string), or defaultExt when it has none that looks valid
	std::string mediaExtension(const std::string& url, const std::string& defaultExt)
	{
		std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(url.substr(0, url.find('?'))));
		if (ext.size() < 2 || ext.size() > 5)
			return defaultExt;

		for (size_t i = 1; i < ext.size(); i++)
			if (!isalnum((unsigned char)ext[i]))
				return defaultExt;

		return ext;
	}

	// True when the media of two runs differ: a new URL means the server file changed, so the cached
	// copy has to be dropped before it is downloaded again.
	bool mediaChanged(const CatalogRecord& a, const CatalogRecord& b)
	{
		for (size_t i = 0; i < (size_t)Media::Count; i++)
			if (a.mediaUrl[i] != b.mediaUrl[i] || a.mediaFile[i] != b.mediaFile[i])
				return true;

		return false;
	}

	// state.json, read by the next run to decide whether an incremental synchronization can start
	// from the previous snapshots. Written through a temporary file, so a crash leaves the old one.
	bool writeState(const std::string& path, const SyncState& state)
	{
		Utils::Json::Document doc;
		const Utils::Json::Value root = doc.root();
		root.getOrAdd("version").setInteger(1);
		root.getOrAdd("server").setText(state.server);
		root.getOrAdd("mapping").setText(state.mapping);
		root.getOrAdd("watermark").setInteger(state.watermark);
		root.getOrAdd("games").setInteger(state.games);
		root.getOrAdd("last_sync").setText(state.lastSync);
		root.getOrAdd("format").setInteger(state.format);

		return writeFileAtomic(path, doc.toString(4));
	}

}   // namespace Romm
