// System pages of the web server: quit and restart, the capability and system lists, the running
// game and idle state, the system logo and one system as JSON. The quit menu runs on the UI thread.
#include "services/HttpServerThreadInternal.h"

#include "ApiSystem.h"
#include "ContentInstaller.h"
#include "FileData.h"
#include "HttpApi.h"
#include "SystemData.h"
#include "ThreadedHasher.h"
#include "Window.h"
#include "guis/GuiMenu.h"
#include "es_rust_web_games.h"
#include "scrapers/ThreadedScraper.h"
#include "utils/Platform.h"
#include "utils/RustText.h"

namespace
{
	bool isIdle()
	{
		return es_web_is_idle(HttpApi::getRunnningGameInfo().empty(), ThreadedScraper::isRunning(), ContentInstaller::isRunning(), ThreadedHasher::isRunning());
	}

	// The picture of a system in the theme. False if it has none.
	bool giveLogo(const std::string& name, WebAnswer& answer)
	{
		SystemData* system = SystemData::getSystem(name);
		const auto theme = system != nullptr ? system->getTheme() : nullptr;
		const ThemeData::ThemeElement* logo = theme != nullptr ? theme->getElement("system", "logo", "image") : nullptr;
		return logo != nullptr && logo->has("path") && answer.file(logo->get<std::string>("path"));
	}
}   // namespace

bool answerSystemPage(const WebRequest& request, WebAnswer& answer, Window* window)
{
	switch (request.page)
	{
	case EsWebPage::Quit:
		Utils::Platform::quitES();
		return true;

	case EsWebPage::QuitMenu:
		window->postToUiThread([window]()
		    { GuiMenu::openQuitMenu_static(window); });
		return true;

	case EsWebPage::Restart:
		Utils::Platform::quitES(Utils::Platform::QuitMode::REBOOT);
		return true;

	case EsWebPage::KillEmulator:
		ApiSystem::getInstance()->emuKill();
		return true;

	case EsWebPage::Capabilities:
		answer.json(HttpApi::getCaps());
		return true;

	case EsWebPage::Systems:
		answer.json(HttpApi::getSystemList());
		return true;

	case EsWebPage::RunningGame:
	{
		const std::string game = HttpApi::getRunnningGameInfo();
		std::string body;
		uint16_t status = 200;
		es_web_running_game_reply(Utils::RustText::view(game), &body, Utils::RustText::append, &status);
		answer.json(body, status);
		return true;
	}

	// Achievements of the running game, unlocked first ({} when it has none to show)
	case EsWebPage::Achievements:
		answer.json(HttpApi::getRunningGameAchievements());
		return true;

	case EsWebPage::IsIdle:
	{
		std::string body;
		uint16_t status = 200;
		es_web_idle_reply(isIdle(), &body, Utils::RustText::append, &status);
		answer.json(body, status);
		return true;
	}

	case EsWebPage::Logo:
		if (!giveLogo(request.system, answer))
			answer.html(404, "404 not found");
		return true;

	case EsWebPage::System:
	{
		SystemData* system = SystemData::getSystem(request.system);
		if (system != nullptr)
			answer.json(HttpApi::ToJson(system, request.wantsPaths));
		else
			answer.html(404, "404 not found");
		return true;
	}

	default:
		return false;
	}
}
