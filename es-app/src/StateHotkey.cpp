#include "StateHotkey.h"

#include "Log.h"
#include "UinputKeyboard.h"
#include "InputCodes.h"
#include "es_rust_control_center.h"
#include "utils/RustText.h"

#include <cstdint>
#include <ctime>

namespace
{
	constexpr auto kDelay = std::chrono::seconds(5);
}   // namespace

StateHotkey::StateHotkey(const std::string& fileName, int slot, const std::string& emulator)
{
	if (emulator != "azahar" || slot < 0 || slot > 10 || fileName.empty())
		return;

	mSlot = slot;
	mEnabled = true;
	mStart = std::chrono::steady_clock::now();

	if (mSlot > 0 && !es_azahar_make_newest(Utils::RustText::view(fileName), static_cast<uint64_t>(std::time(nullptr))))
	{
		// Ctrl+V would load another slot; let the player pick the state in Azahar instead.
		LOG(LogWarning) << "StateHotkey: cannot update " << fileName << ", not loading it automatically";
		mEnabled = false;
	}
}

void StateHotkey::poll()
{
	if (!mEnabled || mSent || std::chrono::steady_clock::now() - mStart < kDelay)
		return;

	mSent = true;

	UinputKeyboard keyboard;
	if (!keyboard.open())
		return;

	if (mSlot == 0)
	{
		keyboard.pressWithCtrl(KEY_F2);
		LOG(LogInfo) << "StateHotkey: loading the Azahar quick state";
	}
	else
	{
		keyboard.pressWithCtrl(KEY_V);
		LOG(LogInfo) << "StateHotkey: loading Azahar state slot " << mSlot;
	}
}
