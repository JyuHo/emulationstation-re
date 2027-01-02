#include "MameNames.h"

#include "es_rust.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "Log.h"

// Path of a resource, or nothing if it does not exist
static std::string existingResource(const std::string& name)
{
	const std::string path = ResourceManager::getInstance()->getResourcePath(name);
	return Utils::FileSystem::exists(path) ? path : "";
}

MameNames::MameNames()
{
	const std::string roms = existingResource(":/arcaderoms.xml");
	const std::string games = existingResource(":/gamesdb.xml");
	LOG(LogInfo) << "Parsing XML files \"" << roms << "\" and \"" << games << "\"...";

	mArcade = es_arcade_open(Utils::RustText::view(roms), Utils::RustText::view(games), nullptr, [](void*, EsText file, EsText error)
	    { LOG(LogError) << "Error parsing XML file \"" << Utils::RustText::text(file) << "\"!\n	" << Utils::RustText::text(error); });
	es_arcade_share(mArcade);
}

MameNames::~MameNames()
{
	es_arcade_share(nullptr);
	es_arcade_close(mArcade);
}

std::string MameNames::getRealName(const std::string& _mameName)
{
	std::string name;
	es_arcade_name(mArcade, Utils::RustText::view(_mameName), &name, Utils::RustText::append);
	return name;
}

std::string MameNames::getCloneOf(const std::string& _romName)
{
	std::string parent;
	es_arcade_clone_of(mArcade, Utils::RustText::view(_romName), &parent, Utils::RustText::append);
	return parent;
}

bool MameNames::isBiosOrDevice(const std::string& _biosName)
{
	return es_arcade_has(mArcade, Utils::RustText::view(_biosName), ES_ARCADE_BIOS | ES_ARCADE_DEVICE);
}

bool MameNames::isVertical(const std::string& _nameName)
{
	return es_arcade_has(mArcade, Utils::RustText::view(_nameName), ES_ARCADE_VERTICAL);
}

bool MameNames::isLightgun(const std::string& _nameName, const std::string& systemName, bool isArcade)
{
	return es_arcade_game_has(mArcade, Utils::RustText::view(_nameName), Utils::RustText::view(systemName), isArcade, ES_ARCADE_GUN);
}

bool MameNames::isWheel(const std::string& _nameName, const std::string& systemName, bool isArcade)
{
	return es_arcade_game_has(mArcade, Utils::RustText::view(_nameName), Utils::RustText::view(systemName), isArcade, ES_ARCADE_WHEEL);
}

bool MameNames::isTrackball(const std::string& _nameName, const std::string& systemName, bool isArcade)
{
	return es_arcade_game_has(mArcade, Utils::RustText::view(_nameName), Utils::RustText::view(systemName), isArcade, ES_ARCADE_TRACKBALL);
}

bool MameNames::isSpinner(const std::string& _nameName, const std::string& systemName, bool isArcade)
{
	return es_arcade_game_has(mArcade, Utils::RustText::view(_nameName), Utils::RustText::view(systemName), isArcade, ES_ARCADE_SPINNER);
}
