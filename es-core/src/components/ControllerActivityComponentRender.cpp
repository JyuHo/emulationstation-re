#include "components/ControllerActivityComponent.h"

#include "es_rust_core_components_b.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "resources/TextureResource.h"
#include "utils/RustText.h"
#include "InputManager.h"
#include "Settings.h"

// The status strip is laid out and drawn by Rust (es-utils/src/activity_widget.rs). The items are
// gathered here from the pads, guns, network and battery so that the C++ callers keep their state.

void ControllerActivityComponent::render(const Transform4x4f& parentTrans)
{
	if (!isVisible())
		return;

	const auto& playerJoysticks = InputManager::getInstance()->lastKnownPlayersDeviceIndexes();
	std::vector<EsActivityPadInput> pads;
	pads.reserve(MAX_PLAYERS);

	for (int player = 0; player < MAX_PLAYERS; player++)
	{
		PlayerPad& pad = mPads[player];
		pad.index = -1;

		auto it = playerJoysticks.find(player);
		const bool present = it != playerJoysticks.cend() && it->second.index >= 0 && it->second.index < MAX_PLAYERS;
		if (present)
		{
			pad.index = it->second.index;
			pad.batteryLevel = it->second.batteryLevel;
			pad.isWheel = it->second.isWheel;
		}

		pads.push_back({ present, pad.batteryLevel, pad.isWheel, pad.keyState });
	}

	std::vector<EsActivityGunInput> guns;
	for (Gun* gun : InputManager::getInstance()->getGuns())
		guns.push_back({ gun->isMouse(), gun->isLButtonDown() || gun->isRButtonDown() });

	const std::string showBattery = Settings::getInstance()->getString("ShowBattery");
	EsActivityItemsInput input = {};
	input.view = static_cast<uint32_t>(mView);
	input.showControllerActivity = Settings::ShowControllerActivity();
	input.showControllerBattery = Settings::ShowControllerBattery();
	input.showNetwork = Settings::ShowNetworkIndicator();
	input.networkConnected = mNetworkConnected;
	input.planeModeEnabled = mPlanemodeEnabled;
	input.hasPlaneModeImage = mPlanemodeImage != nullptr;
	input.hasNetworkImage = mNetworkImage != nullptr;
	input.batteryHas = mBatteryInfo.hasBattery;
	input.batteryLevel = mBatteryInfo.level;
	input.hasBatteryImage = mBatteryImage != nullptr;
	input.showBattery = Utils::RustText::view(showBattery);
	input.pads = pads.data();
	input.padCount = pads.size();
	input.guns = guns.data();
	input.gunCount = guns.size();

	const bool hasText = es_activity_has_text(&input);
	if (hasText && mBatteryFont == nullptr)
		mBatteryFont = Font::get(es_activity_font_size(mSize.y(), Renderer::isSmallScreen()), FONT_PATH_REGULAR);

	const EsTexture* pictures[6] = {
		TextureResource::handle(mPadTexture),
		TextureResource::handle(mWheelTexture),
		TextureResource::handle(mGunTexture),
		TextureResource::handle(mPlanemodeImage),
		TextureResource::handle(mNetworkImage),
		TextureResource::handle(mBatteryImage)
	};
	const uint32_t colors[3] = { mColorShift, mActivityColor, mHotkeyColor };
	es_activity_apply(state(), hasText ? mBatteryFont->rust() : nullptr, mSpacing, mColorShift,
	    es_activity_side(static_cast<uint8_t>(mHorizontalAlignment)), Settings::DebugImage(), &input, pictures, colors);

	RustComponent::render(parentTrans);
}
