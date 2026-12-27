#include "LaunchFollower.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Window.h"
#include "challenges/ChallengePlay.h"
#include "guis/GuiMsgBox.h"
#include "versus/VersusPlay.h"

#include <es-launcher/Launcher.h>

std::unique_ptr<LaunchFollower> LaunchFollower::create(Window* window, const LaunchGameOptions& options)
{
	if (options.challenge != nullptr)
		return std::make_unique<ChallengePlay>(window, options);
	if (options.versus != nullptr)
		return std::make_unique<VersusPlay>(window, options.versus);
	return std::make_unique<LaunchFollower>();
}

bool LaunchFollower::start(const es::launcher::Launch*)
{
	return true;
}

int LaunchFollower::commandPort(const es::launcher::Launch* launch)
{
	return launch != nullptr && launch->context().challenge.has_value() ? launch->context().challenge->commandPort : 0;
}

void LaunchFollower::showError(Window* window, const std::string& message)
{
	window->pushGui(new GuiMsgBox(window, message, _("OK"), nullptr, GuiMsgBoxIcon::ICON_ERROR));
}
