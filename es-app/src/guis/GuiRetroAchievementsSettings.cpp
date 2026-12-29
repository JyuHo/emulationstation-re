#include "GuiRetroAchievementsSettings.h"
#include "ThreadedHasher.h"
#include "GuiHashStart.h"
#include "SystemConf.h"
#include "ApiSystem.h"
#include "RetroAchievements.h"

#include "guis/GuiMsgBox.h"
#include "guis/SettingsRow.h"
#include "components/SwitchComponent.h"
#include "components/OptionListComponent.h"
#include "es_rust_achievements_page.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	// The server is asked for a token when the account is switched on, or when it changes
	void addAccountState(Window* window, GuiSettings* page)
	{
		const bool retroachievementsEnabled = SystemConf::getInstance()->getBool("global.retroachievements");
		const std::string username = SystemConf::getInstance()->get("global.retroachievements.username");
		const std::string password = SystemConf::getInstance()->get("global.retroachievements.password");

		auto retroachievements_enabled = std::make_shared<SwitchComponent>(window, retroachievementsEnabled);
		page->addWithLabel(_("RETROACHIEVEMENTS"), retroachievements_enabled);

		page->addSaveFunc([retroachievementsEnabled, retroachievements_enabled, username, password, window]
		    {
			const bool newEnabled = retroachievements_enabled->getState();
			std::string newUsername = SystemConf::getInstance()->get("global.retroachievements.username");
			std::string newPassword = SystemConf::getInstance()->get("global.retroachievements.password");
			std::string token = SystemConf::getInstance()->get("global.retroachievements.token");
			bool newState = newEnabled;

			const EsRaAccountSave save = es_ra_account_save(retroachievementsEnabled, newEnabled, view(username), view(password), view(newUsername), view(newPassword), view(token));
			if (save == EsRaAccountSave::TestAccount)
			{
				std::string tokenOrError;
				if (RetroAchievements::testAccount(newUsername, newPassword, tokenOrError))
				{
					SystemConf::getInstance()->set("global.retroachievements.token", tokenOrError);
				}
				else
				{
					SystemConf::getInstance()->set("global.retroachievements.token", "");

					window->pushGui(new GuiMsgBox(window, _("UNABLE TO ACTIVATE RETROACHIEVEMENTS:") + "\n" + tokenOrError, _("OK"), nullptr, GuiMsgBoxIcon::ICON_ERROR));
					retroachievements_enabled->setState(false);
					newState = false;
				}
			}
			else if (save == EsRaAccountSave::ClearToken)
				SystemConf::getInstance()->set("global.retroachievements.token", "");

			if (SystemConf::getInstance()->setBool("global.retroachievements", newState))
				if (!ThreadedHasher::isRunning() && newState)
					ThreadedHasher::start(window, ThreadedHasher::HASH_CHEEVOS_MD5, false, true); });
	}

	void addUnlockSound(Window* window, GuiSettings* page)
	{
		auto installedRSounds = ApiSystem::getInstance()->getRetroachievementsSoundsList();
		if (installedRSounds.empty())
			return;

		const std::string currentSound = SystemConf::getInstance()->get("global.retroachievements.sound");
		auto rsounds_choices = std::make_shared<OptionListComponent<std::string>>(window, _("RETROACHIEVEMENTS UNLOCK SOUND"), false);
		const auto installed = Utils::RustText::views(installedRSounds);
		es_ra_sounds({ installed.data(), installed.size() }, view(currentSound), rsounds_choices.get(), [](void* out, const EsRaSound* sound)
		    {
				auto* choices = static_cast<OptionListComponent<std::string>*>(out);
				choices->add(settingsRowText(sound->label), text(sound->value), sound->selected); });

		page->addWithLabel(_("UNLOCK SOUND"), rsounds_choices);
		page->addSaveFunc([rsounds_choices]
		    { SystemConf::getInstance()->set("global.retroachievements.sound", rsounds_choices->getSelected()); });
	}

	void addOwnRow(Window* window, GuiSettings* page, EsRowAction action)
	{
		switch (action)
		{
		case EsRowAction::AccountState:
			addAccountState(window, page);
			break;
		case EsRowAction::AccountName:
			page->addInputTextConfigRow(_("USERNAME"), "global.retroachievements.username", false);
			break;
		case EsRowAction::AccountPassword:
			page->addInputTextConfigRow(_("PASSWORD"), "global.retroachievements.password", true);
			break;
		case EsRowAction::AccountKey:
			page->addInputTextConfigRow(_("WEB API KEY"), "CheevosWebAPIKey", true, true);
			break;
		case EsRowAction::UnlockSound:
			addUnlockSound(window, page);
			break;
		case EsRowAction::IndexGames:
			if (ThreadedHasher::checkCloseIfRunning(window))
				window->pushGui(new GuiHashStart(window, ThreadedHasher::HASH_CHEEVOS_MD5));
			break;
		default:
			break;
		}
	}
}   // namespace

GuiRetroAchievementsSettings::GuiRetroAchievementsSettings(Window* window)
    : GuiSettings(window, _("RETROACHIEVEMENTS SETTINGS").c_str())
{
	addPart(EsSettingsPart::Achievements, { .open = [this, window](EsRowAction action)
	                                          { addOwnRow(window, this, action); } });
}
