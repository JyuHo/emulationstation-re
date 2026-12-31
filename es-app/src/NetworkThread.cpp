#include "NetworkThread.h"
#include "ApiSystem.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "SystemConf.h"
#include "guis/GuiMsgBox.h"
#include "LocaleES.h"
#include "Log.h"
#include <chrono>
#include <vector>
#include <SDL3/SDL.h>

#include "watchers/BatteryLevelWatcher.h"
#include "watchers/NetworkStateWatcher.h"
#include "RetroAchievements.h"
#include "Settings.h"
#include "updates/SelfUpdater.h"
#include "utils/StringUtil.h"

NetworkThread::NetworkThread(Window* window) : mWindow(window)
{
	WatchersManager* mgr = WatchersManager::getInstance();

	mgr->RegisterComponent(&mCheckCheevosTokenComponent);
	mgr->RegisterComponent(&mCheckSelfUpdateComponent);
	mgr->RegisterComponent(new BatteryLevelWatcher());
	mgr->RegisterComponent(new NetworkStateWatcher());

	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::PADSINFO))
		mgr->RegisterComponent(&mCheckPadsBatteryLevelComponent);

	mgr->RegisterNotify(this);

	LOG(LogDebug) << "NetworkThread : Starting";
	InputManager::joystickChanged += this;
}

CheckPadsBatteryLevelComponent::CheckPadsBatteryLevelComponent()
{
	mEnabled = ApiSystem::getInstance()->isScriptingSupported(ApiSystem::PADSINFO);
}

bool CheckPadsBatteryLevelComponent::check()
{
	using Utils::RustText::view;
	auto padsInfo = ApiSystem::getInstance()->getPadsInfo();

	if (mPadsInfo.size() == padsInfo.size())
		for (auto& pad : padsInfo)
			pad.battery = es_network_pad_battery(view(pad.status), pad.battery);

	const auto makePads = [](const std::vector<PadInfo>& pads)
	{
		std::vector<EsNetworkPad> views;
		views.reserve(pads.size());
		for (const PadInfo& pad : pads)
			views.push_back({ pad.id, Utils::RustText::view(pad.name), Utils::RustText::view(pad.device), Utils::RustText::view(pad.status), Utils::RustText::view(pad.path), pad.battery });
		return views;
	};
	const auto oldPads = makePads(mPadsInfo);
	const auto newPads = makePads(padsInfo);
	const bool changed = es_network_pads_changed(oldPads.data(), oldPads.size(), newPads.data(), newPads.size());

	mPadsInfo = padsInfo;
	return changed;
}

bool CheckCheevosTokenComponent::enabled()
{
	return SystemConf::getInstance()->getBool("global.retroachievements");
};

bool CheckCheevosTokenComponent::check()
{
	if (!enabled())
		return false;

	const std::string cheevosUsername = SystemConf::getInstance()->get("global.retroachievements.username");
	const std::string cheevosPassword = SystemConf::getInstance()->get("global.retroachievements.password");

	if (!es_network_cheevos_check_enabled(true, Utils::RustText::view(cheevosUsername), Utils::RustText::view(cheevosPassword)))
		return false;

	std::string tokenOrError;
	if (RetroAchievements::testAccount(cheevosUsername, cheevosPassword, tokenOrError))
	{
		const std::string savedToken = SystemConf::getInstance()->get("global.retroachievements.token");
		if (!es_network_token_changed(Utils::RustText::view(tokenOrError), Utils::RustText::view(savedToken)))
		{
			LOG(LogInfo) << "[CheckCheevosTokenComponent] Cheevos token is unchanged.";
		}
		else
		{
			LOG(LogInfo) << "[CheckCheevosTokenComponent] Generated a new cheevos token, saving.";
			mLastToken = tokenOrError;
			return true;
		}
	}
	else
	{
		LOG(LogError) << "[CheckCheevosTokenComponent] Failed to generate a new cheevos token: " << tokenOrError;		
	}

	return false;
}

bool CheckSelfUpdateComponent::enabled()
{
	return Settings::getInstance()->getBool("CheckUpdatesAtStartup");
}

bool CheckSelfUpdateComponent::check()
{
	if (!es_api_ip_connected(Utils::RustText::view(ApiSystem::getInstance()->getIpAddress())))
		return false;

	auto release = SelfUpdater::fetchLatest(); // logs its errors, nothing is shown
	if (!release || release->version.empty() || release->version == mNotifiedVersion)
		return false;

	auto current = ApiSystem::getInstance()->getVersion();
	if (!es_self_update_should_notify(Utils::RustText::view(release->version), Utils::RustText::view(current), Utils::RustText::view(mNotifiedVersion)))
		return false;

	LOG(LogInfo) << "Updates: version " << release->version << " is available (running " << current << ")";
	mNotifiedVersion = release->version;
	return true;
}

void NetworkThread::onJoystickChanged()
{
	WatchersManager::getInstance()->ResetComponent(&mCheckPadsBatteryLevelComponent);
}

void NetworkThread::OnWatcherChanged(IWatcher* component)
{
	if (component == &mCheckPadsBatteryLevelComponent)
	{
		auto pads = mCheckPadsBatteryLevelComponent.getPadsInfo();

		mWindow->postToUiThread([pads]()
		    { for (const auto& pad : pads) InputManager::getInstance()->updateBatteryLevel(pad.id, pad.device, pad.path, pad.battery); });
		return;
	}

	if (component == &mCheckSelfUpdateComponent)
	{
		auto text = Utils::String::format(_("UPDATE %s AVAILABLE").c_str(), mCheckSelfUpdateComponent.getVersion().c_str());
		mWindow->displayCornerNotificationMessage(_U("\uF019  ") + text, 8000);
		return;
	}

	if (component == &mCheckCheevosTokenComponent)
	{
		auto token = mCheckCheevosTokenComponent.getLastToken();

		mWindow->postToUiThread([token]() 
			{ 
				SystemConf::getInstance()->set("global.retroachievements.token", token);
				SystemConf::getInstance()->saveSystemConf();
			});

		return;
	}
}