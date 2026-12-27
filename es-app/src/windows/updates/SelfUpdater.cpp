// TODO: the updates of Windows, with its installer
#include "updates/SelfUpdater.h"

std::string SelfUpdater::helperPath()
{
	return "";
}

std::string SelfUpdater::platform()
{
	return "";
}

bool SelfUpdater::canInstall(const std::string&)
{
	return false;
}

SelfUpdater::Result SelfUpdater::install(const Progress&)
{
	return Result("", -1);
}
