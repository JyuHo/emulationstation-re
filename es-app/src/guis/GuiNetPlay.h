#pragma once

#include "GuiComponent.h"
#include "components/ComponentGrid.h"
#include "components/ComponentList.h"
#include "components/BusyComponent.h"
#include "components/NinePatchComponent.h"
#include "components/TextComponent.h"
#include "guis/NetPlayGame.h"
#include <memory>
#include <string>
#include <vector>
#include <thread>
#include <atomic>

class HttpReq;

// The games that wait for players: those of the lobby of RetroArch, and those of the local network, that answer during
// 20 seconds. Their rules are in Rust: rust/es-utils/src/netplay_lobby.rs
class GuiNetPlay : public GuiComponent 
{
public:
	GuiNetPlay(Window* window);
	~GuiNetPlay() override;

	void update(int deltaTime) override;
	void render(const Transform4x4f &parentTrans) override;
	void onSizeChanged() override;
	bool input(InputConfig* config, Input input) override;
	std::vector<HelpPrompt> getHelpPrompts() override;

	bool hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult = nullptr) override;
	bool onMouseClick(int button, bool pressed, int x, int y) override;

private:
	void startRequest();
	void askLan();
	void readLan();
	void readLobby(const std::string& json);   // in its thread
	void updateRequest();
	void waitForReading();
	void showGames();
	void showGame(const NetPlayGame& game);
	void launchGame(const NetPlayGame& game);

	int mLanSocket;
	int mLanTime;   // since the question, in milliseconds

	NinePatchComponent				mBackground;
	ComponentGrid					mGrid;

	std::shared_ptr<TextComponent>	mTitle;
	std::shared_ptr<TextComponent>	mSubtitle;

	std::shared_ptr<ComponentList>	mList;

	std::shared_ptr<ComponentGrid>	mHeaderGrid;
	std::shared_ptr<ComponentGrid>	mButtonGrid;

	BusyComponent					mBusyAnim;

	std::unique_ptr<HttpReq>		mLobbyRequest;

	std::vector<NetPlayGame> mGames;        // that are shown
	std::vector<size_t> mShown;             // the place of the game of each row
	std::vector<NetPlayGame> mLobbyGames;   // of the thread, until it is done
	std::thread mReading;
	std::atomic<bool> mIsRead;
	std::atomic<bool> mIsClosed;
};
