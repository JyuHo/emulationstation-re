// The themes that GitHub has, and the packages of Batocera. The caller removes what a download that failed has left.
#include "ApiSystem.h"

#include "LocaleES.h"
#include "services/WebRequests.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

using Utils::RustText::append;
using Utils::RustText::view;

std::string ApiSystem::getGitRepositoryDefaultBranch(const std::string& url)
{
	std::string branch;
	const EsWeb web = webRequests();
	es_repository_branch(&web, view(url), &branch, append);
	return branch;
}

bool ApiSystem::downloadGitRepository(const std::string& url, const std::string& branch, const std::string& fileName, const std::string& label, const std::function<void(const std::string)>& func, int64_t defaultDownloadSize)
{
	using Report = std::function<void(const std::string)>;
	const auto show = [](void* out, const uint8_t* data, size_t length) noexcept
	{
		const Report& report = *static_cast<const Report*>(out);
		if (report)
			report(std::string(reinterpret_cast<const char*>(data), length));
	};
	const std::string text = _("Downloading") + " " + label;
	const EsWeb web = webRequests();
	const EsDownload what = { view(url), view(fileName), view(text), defaultDownloadSize };
	return es_download_repository(&web, view(branch), &what, const_cast<Report*>(&func), show);
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
std::pair<std::string, int> ApiSystem::installBatoceraStorePackage(std::string name, const std::function<void(const std::string)>& func)
{
	return executeScript("batocera-store install " + Utils::String::shellQuote(name), func);
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
std::pair<std::string, int> ApiSystem::uninstallBatoceraStorePackage(std::string name, const std::function<void(const std::string)>& func)
{
	return executeScript("batocera-store remove " + Utils::String::shellQuote(name), func);
}
