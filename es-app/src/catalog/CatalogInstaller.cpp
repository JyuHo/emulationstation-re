#include "catalog/CatalogInstaller.h"
#include "catalog/CatalogInstallerUtils.h"
#include "es_rust.h"

#include "HttpReq.h"
#include "LocaleES.h"
#include "Log.h"
#include "Paths.h"
#include "SystemConf.h"
#include "services/WebRequests.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <filesystem>

namespace fs = std::filesystem;
using namespace catalog;
using namespace CatalogInstallerUtils;
using Utils::RustText::append;
using Utils::RustText::view;

std::mutex CatalogInstaller::mLock;
std::optional<Catalog> CatalogInstaller::mCatalog;

std::string CatalogInstaller::catalogUrl()
{
	const std::string url = SystemConf::getInstance()->get("global.catalog.url");
	std::string result;
	es_catalog_url(view(url), &result, append);
	return result;
}

std::string CatalogInstaller::emulatorsPath()
{
	return Paths::getEmulatorsPath();
}
std::string CatalogInstaller::coresPath()
{
	return Paths::getCoresPath();
}
std::string CatalogInstaller::installedPath()
{
	std::string path;
	es_catalog_installed_path(view(emulatorsPath()), &path, append);
	return path;
}

std::optional<Catalog> CatalogInstaller::fetchCatalog(std::string* error)
{
	auto url = catalogUrl();
	auto arch = hostArchitecture();
	auto cacheFile = downloadsPath() + "/catalog.json";

	std::string json;
	HttpReq request(url);
	if (request.wait())
	{
		json = request.getContent();
		Utils::FileSystem::createDirectory(downloadsPath());
	}
	else
	{
		LOG(LogWarning) << "Catalog: cannot download " << url << ": " << request.getErrorMsg() << ", using the last copy";
		json = Utils::FileSystem::readAllText(cacheFile);
	}

	std::string why;
	auto parsed = parseCatalog(json, arch, url, &why);
	if (!parsed)
	{
		LOG(LogError) << "Catalog: " << url << " is not usable: " << why;
		if (error)
			*error = json.empty() ? _("Cannot download the catalog") : why;
		return std::nullopt;
	}

	if (request.status() == HttpReq::REQ_SUCCESS)
		Utils::FileSystem::writeAllText(cacheFile, json);

	std::lock_guard<std::mutex> lock(mLock);
	mCatalog = parsed;
	return parsed;
}

std::optional<Catalog> CatalogInstaller::currentCatalog(std::string* error)
{
	{
		std::lock_guard<std::mutex> lock(mLock);
		if (mCatalog)
			return mCatalog;
	}
	return fetchCatalog(error);
}

Installed CatalogInstaller::loadInstalled()
{
	std::lock_guard<std::mutex> lock(mLock);
	Installed installed = Installed::parse(Utils::FileSystem::readAllText(installedPath()));
	installed.moveTo(emulatorsPath());
	return installed;
}

bool CatalogInstaller::saveInstalled(const Installed& installed)
{
	std::lock_guard<std::mutex> lock(mLock);

	std::error_code ec;
	fs::create_directories(emulatorsPath(), ec);

	// Write next to it, then rename: es-launcher may be reading it
	auto tmp = installedPath() + ".tmp";
	Utils::FileSystem::writeAllText(tmp, installed.toJson());
	fs::rename(tmp, installedPath(), ec);
	return !ec;
}

bool CatalogInstallerUtils::download(const std::string& url, const std::string& file, const std::string& label, const CatalogInstaller::Progress& progress)
{
	Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(file));
	Utils::FileSystem::removeFile(file);

	const std::string text = _("Downloading") + " " + label;
	const auto show = [](void* out, const uint8_t* data, size_t length) noexcept
	{ report(*static_cast<const CatalogInstaller::Progress*>(out), std::string(reinterpret_cast<const char*>(data), length)); };
	const EsWeb web = webRequests();
	const EsDownload what = { view(url), view(file), view(text), 0 };
	std::string error;
	if (es_download(&web, &what, const_cast<CatalogInstaller::Progress*>(&progress), show, &error, append))
		return true;

	LOG(LogError) << "Catalog: cannot download " << url << ": " << error;
	Utils::FileSystem::removeFile(file);
	return false;
}
