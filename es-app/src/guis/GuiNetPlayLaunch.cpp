#include "guis/GuiNetPlay.h"

#include "FileData.h"
#include "LocaleES.h"
#include "es_rust_ui_final_guards.h"
#include "guis/GuiSettings.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"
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

	auto add = [this, choices, options, file = game.file](const std::string& name, NetPlayMode mode)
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
	es_netplay_launch_choices(&add, [](void* out, const EsNetplayLaunchChoice* choice)
	    { (*static_cast<decltype(add)*>(out))(Utils::RustText::text(choice->icon) + settingsRowText(choice->label), choice->isWatch ? NetPlayMode::SPECTATOR : NetPlayMode::CLIENT); });

	mWindow->pushGui(choices);
}
