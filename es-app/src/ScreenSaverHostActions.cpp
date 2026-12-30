// The events, the views, the power saver and the audio as the Rust screensaver sees them.
#include "ScreenSaverHostInternal.h"

#include "ApiSystem.h"
#include "AudioManager.h"
#include "PowerSaver.h"
#include "Scripting.h"
#include "es_rust_screensaver.h"
#include "utils/RustText.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"

#include <cstdint>
#include <string>
#include <vector>

using Utils::RustText::text;

namespace
{

	void fireEvent(void*, EsText nameText, EsTexts args) noexcept
	{
		std::vector<std::string> values;
		for (size_t i = 0; i < args.count; ++i)
			values.push_back(text(args.items[i]));
		const std::string a1 = values.size() > 0 ? values[0] : "";
		const std::string a2 = values.size() > 1 ? values[1] : "";
		const std::string a3 = values.size() > 2 ? values[2] : "";
		Scripting::fireEvent(text(nameText), a1, a2, a3);
	}

	uint8_t viewing(void*) noexcept
	{
		if (ViewController::get() == nullptr)
			return 0;
		switch (ViewController::get()->getState().viewing)
		{
		case ViewController::GAME_LIST:
			return 1;
		case ViewController::SYSTEM_SELECT:
			return 2;
		default:
			return 0;
		}
	}

	uint64_t gameListCursor(void*) noexcept
	{
		ViewController* controller = ViewController::get();
		if (controller == nullptr || controller->getState().viewing != ViewController::GAME_LIST)
			return 0;
		const auto view = controller->getGameListView(controller->getState().getSystem(), false);
		FileData* cursor = view ? view->getCursor() : nullptr;
		return reinterpret_cast<uint64_t>(cursor);
	}

	void selectedSystemName(void*, void* out, EsAppend append) noexcept
	{
		ViewController* controller = ViewController::get();
		if (controller == nullptr)
			return;
		if (SystemData* system = controller->getSelectedSystem())
			screenSaverHostGive(system->getName(), out, append);
	}

	bool suspendSupported(void*) noexcept
	{
		return ApiSystem::getInstance()->isScriptingSupported(ApiSystem::SUSPEND);
	}

	void suspend(void*) noexcept
	{
		ApiSystem::getInstance()->suspend();
	}

	int32_t powerMode(void*) noexcept
	{
		return static_cast<int32_t>(PowerSaver::getMode());
	}

	void powerSaverRunning(void*, bool running) noexcept
	{
		PowerSaver::runningScreenSaver(running);
	}

	void audioDeinit(void*) noexcept
	{
		AudioManager::getInstance()->deinit();
	}

	void audioInit(void*) noexcept
	{
		AudioManager::getInstance()->init();
	}

	void audioChangePlaylist(void*) noexcept
	{
		ViewController* controller = ViewController::get();
		if (controller == nullptr)
			return;
		const auto& state = controller->getState();
		if (state.viewing != ViewController::GAME_LIST && state.viewing != ViewController::SYSTEM_SELECT)
			return;
		AudioManager::getInstance()->changePlaylist(state.getSystem()->getTheme(), true);
	}

	void audioPlayRandomMusic(void*) noexcept
	{
		AudioManager::getInstance()->playRandomMusic();
	}
}   // namespace

void screenSaverHostFillActions(EsSaverHost& host)
{
	host.fireEvent = fireEvent;
	host.viewing = viewing;
	host.gameListCursor = gameListCursor;
	host.selectedSystemName = selectedSystemName;
	host.suspendSupported = suspendSupported;
	host.suspend = suspend;
	host.powerMode = powerMode;
	host.powerSaverRunning = powerSaverRunning;
	host.audioDeinit = audioDeinit;
	host.audioInit = audioInit;
	host.audioChangePlaylist = audioChangePlaylist;
	host.audioPlayRandomMusic = audioPlayRandomMusic;
}
