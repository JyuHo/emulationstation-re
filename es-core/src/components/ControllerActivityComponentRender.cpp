#include "components/ControllerActivityComponent.h"

#include "es_rust_activity.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "resources/TextureResource.h"
#include "utils/RustText.h"
#include "InputManager.h"
#include "Settings.h"

// The status strip is laid out and drawn by Rust (es-utils/src/activity_widget.rs). The items are
// gathered here from the pads, guns, network and battery so that the C++ callers keep their state.

// The pads, then the guns
void ControllerActivityComponent::addPads(std::vector<BarItem>& items)
{
	const bool showBattery = Settings::ShowControllerBattery();
	const auto& playerJoysticks = InputManager::getInstance()->lastKnownPlayersDeviceIndexes();

	for (int player = 0; player < MAX_PLAYERS; player++)
	{
		PlayerPad& pad = mPads[player];
		pad.index = -1;

		auto it = playerJoysticks.find(player);
		if (it == playerJoysticks.cend() || it->second.index < 0 || it->second.index >= MAX_PLAYERS)
			continue;

		pad.index = it->second.index;
		pad.batteryLevel = it->second.batteryLevel;
		pad.isWheel = it->second.isWheel;

		unsigned int color = mColorShift;
		if (pad.keyState != 0)
			color = pad.keyState == 1 ? mActivityColor : mHotkeyColor;

		const bool hasText = showBattery && pad.batteryLevel >= 0;
		items.push_back({ pad.isWheel ? mWheelTexture : mPadTexture, color, static_cast<unsigned char>(pad.isWheel ? 2 : 1), hasText ? std::to_string(pad.batteryLevel) + "% " : "" });
	}

	for (Gun* gun : InputManager::getInstance()->getGuns())
		if (!gun->isMouse())
			items.push_back({ mGunTexture, gun->isLButtonDown() || gun->isRButtonDown() ? mActivityColor : mColorShift, 1, "" });
}

std::vector<ControllerActivityComponent::BarItem> ControllerActivityComponent::getItems()
{
	std::vector<BarItem> items;
	if ((mView & CONTROLLERS) && Settings::ShowControllerActivity())
		addPads(items);

	if (Settings::ShowNetworkIndicator())
	{
		if ((mView & PLANEMODE) && mPlanemodeEnabled && mPlanemodeImage != nullptr)
			items.push_back({ mPlanemodeImage, mColorShift, 0, "" });
		else if ((mView & NETWORK) && mNetworkConnected && mNetworkImage != nullptr)
			items.push_back({ mNetworkImage, mColorShift, 0, "" });
	}

	const std::string showBattery = Settings::getInstance()->getString("ShowBattery");
	if ((mView & BATTERY) && mBatteryInfo.hasBattery && mBatteryImage != nullptr && !showBattery.empty())
		items.push_back({ mBatteryImage, mColorShift, 0, showBattery == "text" ? std::to_string(mBatteryInfo.level) + "%" : "" });

	return items;
}

void ControllerActivityComponent::render(const Transform4x4f& parentTrans)
{
	if (!isVisible())
		return;

	const std::vector<BarItem> items = getItems();
	bool hasText = false;
	for (const BarItem& item : items)
	{
		if (!item.text.empty())
		{
			hasText = true;
			break;
		}
	}

	if (hasText && mBatteryFont == nullptr)
		mBatteryFont = Font::get(mSize.y() * (Renderer::isSmallScreen() ? 0.55f : 0.70f), FONT_PATH_REGULAR);

	std::vector<EsActivityItem> rustItems;
	rustItems.reserve(items.size());
	for (const BarItem& item : items)
		rustItems.push_back({ TextureResource::handle(item.picture), item.color, item.shape, Utils::RustText::view(item.text) });

	uint8_t side = ALIGN_LEFT;
	if (mHorizontalAlignment == ALIGN_CENTER || mHorizontalAlignment == ALIGN_RIGHT)
		side = static_cast<uint8_t>(mHorizontalAlignment);

	const EsActivitySetup setup = { mSpacing, mColorShift, side, Settings::DebugImage() };
	es_activity_set(state(), hasText ? mBatteryFont->rust() : nullptr, &setup, { rustItems.data(), rustItems.size() });

	RustComponent::render(parentTrans);
}
