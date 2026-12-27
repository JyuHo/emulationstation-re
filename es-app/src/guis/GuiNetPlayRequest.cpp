// The games of the lobby of RetroArch. They are read in a thread: looking for the files of all of them takes time.
#include "guis/GuiNetPlay.h"

#include "HttpReq.h"
#include "LocaleES.h"
#include "Log.h"
#include "Settings.h"
#include "SystemConf.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "utils/RustText.h"

#include <utility>

static constexpr int LAN_TIME = 20000;

void GuiNetPlay::startRequest()
{
	if (mLobbyRequest != nullptr)
		return;

	mList->clear();
	mGames.clear();
	mShown.clear();
	askLan();

	std::string lobby = SystemConf::getInstance()->get("global.netplay.lobby");
	if (lobby.empty())
		lobby = "https://lobby.libretro.com/list/";

	mLobbyRequest = std::make_unique<HttpReq>(lobby);
}

void GuiNetPlay::readLobby(const std::string& json)
{
	const bool isList = es_lobby_read(Utils::RustText::view(json), Settings::NetPlayShowOnlyRelayServerGames(), this, [](void* context, const EsLobbyGame* game)
	    {
		auto* page = static_cast<GuiNetPlay*>(context);
		if (!page->mIsClosed)
			page->mLobbyGames.emplace_back(*game, false); });
	if (!isList)
		LOG(LogError) << "GuiNetPlay - the lobby did not give a list";

	mIsRead = true;
}

void GuiNetPlay::waitForReading()
{
	if (mReading.joinable())
		mReading.join();
}

void GuiNetPlay::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	if (mLanTime < LAN_TIME && !mReading.joinable())
	{
		mLanTime += deltaTime;
		readLan();
	}

	if (mLobbyRequest != nullptr)
	{
		mBusyAnim.update(deltaTime);
		updateRequest();
	}
}

void GuiNetPlay::updateRequest()
{
	if (mReading.joinable())
	{
		if (!mIsRead)
			return;

		waitForReading();
		for (auto& game : mLobbyGames)
			mGames.push_back(std::move(game));
		mLobbyGames.clear();
		mLobbyRequest.reset();
		showGames();
		return;
	}

	const auto status = mLobbyRequest->status();
	if (status == HttpReq::REQ_IN_PROGRESS)
		return;

	if (status == HttpReq::REQ_SUCCESS)
	{
		mIsRead = false;
		mReading = std::thread([this, json = mLobbyRequest->getContent()]
		    { readLobby(json); });
		return;
	}

	// Those of the local network can still be played
	const std::string error = mLobbyRequest->getErrorMsg();
	mLobbyRequest.reset();
	showGames();
	mWindow->pushGui(new GuiMsgBox(mWindow, _("FAILED") + std::string(" : ") + error));
}
