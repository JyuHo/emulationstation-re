#include "versus/VersusProgram.h"

#include "GameLauncher.h"
#include "LocaleES.h"

std::string VersusProgram::find(const Versus& versus)
{
	return versus.isFlycast ? GameLauncher::flycastFile() : GameLauncher::coreFile(versus.core);
}

std::string VersusProgram::notInstalled(const Versus& versus)
{
	return versus.isFlycast ? _("THIS EMULATOR IS NOT INSTALLED:") + " Flycast" : _("THIS CORE IS NOT INSTALLED:") + " " + versus.core;
}
