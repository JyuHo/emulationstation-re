// Lobby requests of the netplay screen: the HTTP list of the Libretro lobby and the UDP discovery
// of the local network. The JSON list is parsed in a thread so that a large lobby does not block
// the UI, and the LAN answers are collected during the first 20 seconds.
#include "guis/GuiNetPlay.h"

#include "HttpReq.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "utils/StringUtil.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <cstring>
#include <string>
#include <thread>
#include <unistd.h>

void GuiNetPlay::startRequest()
{
	if (mLobbyRequest != nullptr)
		return;

	mList->clear();
	mLobbyEntries.clear();
	mLanEntries.clear();

	lanLobbyRequest();

	std::string netPlayLobby = SystemConf::getInstance()->get("global.netplay.lobby");
	if (netPlayLobby.empty())
		netPlayLobby = "https://lobby.libretro.com/list/";

	mLobbyRequest = std::unique_ptr<HttpReq>(new HttpReq(netPlayLobby));
}

void GuiNetPlay::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	if (mLanLobbySocketTimeout < 20000 && mPopulateThread == nullptr)   // allow receiving answers from the LAN for 20 seconds
	{
		mLanLobbySocketTimeout += deltaTime;
		populateFromLan();
	}

	if (mPopulateThread != nullptr)
	{
		mBusyAnim.update(deltaTime);

		if (mThreadFinished)
		{
			populateList();

			if (mList->size() != 0)
				mList->setCursorIndex(0, true);

			mLobbyRequest.reset();

			mPopulateThread->join();
			delete mPopulateThread;
			mPopulateThread = nullptr;
		}
		return;
	}

	if (!mLobbyRequest)
		return;

	auto status = mLobbyRequest->status();
	if (status == HttpReq::REQ_IN_PROGRESS)
	{
		mBusyAnim.update(deltaTime);
		return;
	}

	if (status != HttpReq::REQ_SUCCESS)
	{
		const std::string error = mLobbyRequest->getErrorMsg();
		mLobbyRequest.reset();
		refreshList();   // those of the local network can still be played
		mWindow->pushGui(new GuiMsgBox(mWindow, _("FAILED") + std::string(" : ") + error));
		return;
	}

	if (status == HttpReq::REQ_SUCCESS && mPopulateThread == nullptr)
	{
		auto content = mLobbyRequest->getContent();
		mThreadFinished = false;
		mPopulateThread = new std::thread([&, content]()
		    { populateFromJson(content); });
	}
}

void GuiNetPlay::lanLobbyRequest()
{
	int port = Utils::String::toInteger(SystemConf::getInstance()->get("global.netplay.port"));
	if (port <= 0)
		port = 55435;   // of RetroArch

	mLanLobbySocketTimeout = 0;

	if (mLanLobbySocket < 0)
	{
		mLanLobbySocket = socket(AF_INET, SOCK_DGRAM, 0);
		if (mLanLobbySocket < 0)
			return;

		int broadcastEnable = 1;
		setsockopt(mLanLobbySocket, SOL_SOCKET, SO_BROADCAST, &broadcastEnable, sizeof(broadcastEnable));

		int flags = fcntl(mLanLobbySocket, F_GETFL, 0);
		fcntl(mLanLobbySocket, F_SETFL, flags | O_NONBLOCK);   // NOLINT(bugprone-signed-bitwise)
	}

	uint32_t query_magic = htonl(DISCOVERY_QUERY_MAGIC);

	struct sockaddr_in broadcastAddr;
	memset(&broadcastAddr, 0, sizeof(broadcastAddr));
	broadcastAddr.sin_family = AF_INET;
	broadcastAddr.sin_port = htons(port);
	broadcastAddr.sin_addr.s_addr = htonl(INADDR_BROADCAST);

	sendto(mLanLobbySocket, &query_magic, sizeof(query_magic), 0, (struct sockaddr*)&broadcastAddr, sizeof(broadcastAddr));
}
