#include "guis/GuiNetPlay.h"

#include "FileData.h"
#include "LocaleES.h"
#include "guis/GuiSettings.h"
#include "views/ViewController.h"

void GuiNetPlay::launchGame(const NetPlayGame& game)
{
	LaunchGameOptions options;
	options.ip = game.ip;
	options.port = game.port;
	options.session = game.session;
	options.core = netPlayCore(game.core);

	auto choices = new GuiSettings(mWindow, _("CONNECT TO NETPLAY"));
	choices->setSubTitle(game.name);
	choices->setTag("popup");

	const auto add = [this, choices, options, file = game.file](const std::string& name, NetPlayMode mode)
	{
		choices->addEntry(name, false, [this, choices, options, file, mode]
		    {
			LaunchGameOptions chosen = options;
			chosen.netPlayMode = mode;
			ViewController::get()->launch(file, chosen);

			// this function belongs to the page of the choices
			const auto page = this;
			choices->close();
			delete page; });
	};
	add(_U("\uF144 ") + _("JOIN GAME"), NetPlayMode::CLIENT);
	add(_U("\uF06E ") + _("WATCH GAME"), NetPlayMode::SPECTATOR);

	mWindow->pushGui(choices);
}
