#include "StateHotkey.h"

#include "Log.h"
#include "UinputKeyboard.h"

#include <linux/input-event-codes.h>

#include <cstdint>
#include <cstring>
#include <ctime>
#include <fstream>

namespace
{
	constexpr auto kDelay = std::chrono::seconds(5);

	// Azahar stores the creation time at offset 32 of its 256-byte CST header.
	constexpr std::streamoff kCstTimeOffset = 32;
	constexpr std::size_t kCstHeaderSize = 40;
}   // namespace

StateHotkey::StateHotkey(const std::string& fileName, int slot, const std::string& emulator)
{
	if (emulator != "azahar" || slot < 0 || slot > 10 || fileName.empty())
		return;

	mSlot = slot;
	mFileName = fileName;
	mEnabled = true;
	mStart = std::chrono::steady_clock::now();

	if (mSlot > 0 && !bumpStateTime())
	{
		// Ctrl+V would load another slot; let the player pick the state in Azahar instead.
		LOG(LogWarning) << "StateHotkey: cannot update " << fileName << ", not loading it automatically";
		mEnabled = false;
	}
}

bool StateHotkey::bumpStateTime()
{
	std::fstream file(mFileName, std::ios::in | std::ios::out | std::ios::binary);
	if (!file)
		return false;

	unsigned char header[kCstHeaderSize] = {};
	file.read(reinterpret_cast<char*>(header), sizeof(header));
	if (file.gcount() != static_cast<std::streamsize>(sizeof(header)) || std::memcmp(header, "CST\x1B", 4) != 0)
		return false;

	const std::uint64_t now = static_cast<std::uint64_t>(std::time(nullptr));
	unsigned char encoded[8];
	for (int i = 0; i < 8; ++i)
		encoded[i] = static_cast<unsigned char>((now >> (8u * i)) & 0xFFu);

	file.seekp(kCstTimeOffset, std::ios::beg);
	file.write(reinterpret_cast<const char*>(encoded), sizeof(encoded));
	return file.good();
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
