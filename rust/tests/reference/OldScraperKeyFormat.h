#pragma once

// Copied from es-app/src/scrapers/ScraperKeyFormat.h at tag v4.0.0 (commit 991edc886).
// Namespace only renamed for the test.

#include <string>

namespace OldScraperKeyFormat
{
	std::string urlEncode(const std::string& value);

	std::string screenScraperDevLogin(const std::string& id, const std::string& password, const std::string& compiled);
	std::string gamesDBAPIKey(const std::string& userKey, const std::string& compiled);
	std::string hfsDBLogin(const std::string& user, const std::string& password, const std::string& compiled);
	std::string cheevosLogin(const std::string& user, const std::string& webAPIKey, const std::string& compiled);
}   // namespace OldScraperKeyFormat
