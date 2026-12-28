// The updates of ES on Windows: windows/updates/SelfUpdateInstall.cpp does the work.
#include "updates/SelfUpdater.h"
#include "windows/updates/SelfUpdateInstall.h"

std::string SelfUpdater::helperPath()
{
	return "";
}

std::string SelfUpdater::platform()
{
	return updatePlatform();
}

bool SelfUpdater::canInstall(const std::string& platform)
{
	return updateCanInstall(platform);
}

SelfUpdater::Result SelfUpdater::install(const Progress& progress)
{
	return installUpdate(progress);
}
