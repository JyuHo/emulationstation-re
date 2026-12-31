#include "components/ControllerActivityComponent.h"

#include "resources/TextureResource.h"
#include "utils/StringUtil.h"
#include "ThemeData.h"
#include "InputManager.h"
#include "Settings.h"
#include "es_rust_activity.h"
#include "es_rust_core_components_b.h"
#include "es_rust_window.h"
#include "utils/RustText.h"
#include "utils/Platform.h"
#include "IExternalActivity.h"

#include "watchers/BatteryLevelWatcher.h"
#include "watchers/NetworkStateWatcher.h"

// #define DEVTEST

#define PLAYER_PAD_TIME_MS 150

// Status strip state: controller pads, network/airplane mode and battery text.
// The items are gathered in ControllerActivityComponentRender.cpp and drawn in
// Rust (es-utils/src/activity_widget.rs); theme parsing lives in
// ControllerActivityComponentTheme.cpp. Watchers push battery and network
// changes; update() only rebuilds the battery label when the percentage or
// charging state actually changes. Pads that disappear keep their last state
// for a short timeout so the strip does not flicker when a controller
// reconnects. The theme parser may override every icon and color; the defaults
// only cover missing values.
ControllerActivityComponent::ControllerActivityComponent(Window* window)
    : RustComponent(window), mNetworkConnected(false), mPlanemodeEnabled(false), mBatteryInfoChanged(false)
{
	es_activity_init(state());
	WatchersManager::getInstance()->RegisterNotify(this);
	init();
}

ControllerActivityComponent::~ControllerActivityComponent()
{
	WatchersManager::getInstance()->UnregisterNotify(this);
}

void ControllerActivityComponent::OnWatcherChanged(IWatcher* component)
{
	BatteryLevelWatcher* batteryWatcher = dynamic_cast<BatteryLevelWatcher*>(component);
	if (batteryWatcher != nullptr)
	{
		mWatchedBatteryInfo = batteryWatcher->getBatteryInfo();
		mBatteryInfoChanged = true;
	}

	NetworkStateWatcher* networkWatcher = dynamic_cast<NetworkStateWatcher*>(component);
	if (networkWatcher != nullptr)
	{
		mNetworkConnected = networkWatcher->isConnected();
		mPlanemodeEnabled = networkWatcher->isPlaneMode();
	}
}

void ControllerActivityComponent::init()
{
	mBatteryFont = nullptr;

	mView = CONTROLLERS;

	mColorShift = 0xFFFFFF99;
	mActivityColor = 0xFF3675CA;
	mHotkeyColor = 0x0000FF66;

	mPadTexture = nullptr;
	mGunTexture = nullptr;
	mWheelTexture = nullptr;
	mHorizontalAlignment = ALIGN_LEFT;

	const int32_t screen[2] = { Renderer::getScreenWidth(), Renderer::getScreenHeight() };
	const EsActivityGeometry geometry = es_activity_default_geometry(screen, MAX_PLAYERS);
	mSpacing = geometry.spacing;
	mSize = Vector2f(geometry.size[0], geometry.size[1]);
	mPosition = Vector3f(geometry.position[0], geometry.position[1], geometry.position[2]);

	for (int i = 0; i < MAX_PLAYERS; i++)
		mPads[i].reset();

	mNetworkConnected = false;
	mPlanemodeEnabled = false;

	NetworkStateWatcher* networkWatcher = WatchersManager::GetComponent<NetworkStateWatcher>();
	if (networkWatcher != nullptr)
	{
		mNetworkConnected = networkWatcher->isConnected();
		mPlanemodeEnabled = networkWatcher->isPlaneMode();
	}

	mWatchedBatteryInfo = Utils::Platform::BatteryInformation();
	mBatteryInfoChanged = true;

	BatteryLevelWatcher* batteryWatcher = WatchersManager::GetComponent<BatteryLevelWatcher>();
	if (batteryWatcher != nullptr)
		mWatchedBatteryInfo = batteryWatcher->getBatteryInfo();

	updateBatteryInfo();
}

void ControllerActivityComponent::setColorShift(unsigned int color)
{
	mColorShift = color;
}

void ControllerActivityComponent::onPositionChanged()
{
	GuiComponent::onPositionChanged();

	mBatteryFont = nullptr;
}

void ControllerActivityComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mBatteryFont = nullptr;

	if (mSize.y() > 0 && mPadTexture)
	{
		size_t heightPx = (size_t)Math::round(mSize.y());
		mPadTexture->rasterizeAt(heightPx, heightPx);
	}

	if (mSize.y() > 0 && mGunTexture)
	{
		size_t heightPx = (size_t)Math::round(mSize.y());
		mGunTexture->rasterizeAt(heightPx, heightPx);
	}

	if (mSize.y() > 0 && mWheelTexture)
	{
		size_t heightPx = (size_t)Math::round(mSize.y());
		mWheelTexture->rasterizeAt(heightPx, heightPx);
	}
}

bool ControllerActivityComponent::input(InputConfig* config, Input input)
{
	if (config->getDeviceIndex() != -1 && (input.type == TYPE_BUTTON || input.type == TYPE_HAT))
	{
		int idx = config->getDeviceIndex();
		if (idx >= 0 && idx < MAX_PLAYERS)
		{
			for (int i = 0; i < MAX_PLAYERS; i++)
			{
				if (mPads[i].index == idx)
				{
					const EsActivityPadStart press = es_activity_pad_press(config->isMappedTo("hotkey", input));
					mPads[i].keyState = press.keyState;
					mPads[i].timeOut = press.timeout;
					break;
				}
			}
		}
	}

	return false;
}

void ControllerActivityComponent::update(int deltaTime)
{
	RustComponent::update(deltaTime);

	if (mBatteryInfoChanged)
		updateBatteryInfo();

	if (mView & CONTROLLERS)
	{
		for (int i = 0; i < MAX_PLAYERS; i++)
		{
			PlayerPad& pad = mPads[i];
			if (pad.timeOut == 0)
				continue;

			const EsActivityPadTick tick = es_activity_pad_tick(pad.keyState, pad.timeOut, deltaTime);
			pad.keyState = tick.keyState;
			pad.timeOut = tick.timeout;
		}
	}
}

void ControllerActivityComponent::updateBatteryInfo()
{
	mBatteryInfoChanged = false;

	const auto info = mWatchedBatteryInfo;
	const EsBatteryChangePlan plan = es_battery_change_plan((mView & BATTERY) != 0,
	    mBatteryInfo.hasBattery, mBatteryInfo.isCharging, mBatteryInfo.level,
	    info.hasBattery, info.isCharging, info.level);
	if (plan.clearBattery)
		mBatteryInfo.hasBattery = false;
	if (!plan.apply)
		return;

	if (plan.resetFont)
		mBatteryFont = nullptr;

	if (plan.resetPicture)
	{
		mBatteryImage = nullptr;
		mCurrentBatteryTexture = "";
	}

	mBatteryInfo = info;

	if (mBatteryInfo.hasBattery)
	{
		const EsText pictures[] = { Utils::RustText::view(mIncharge), Utils::RustText::view(mFull), Utils::RustText::view(mAt75), Utils::RustText::view(mAt50), Utils::RustText::view(mAt25), Utils::RustText::view(mEmpty) };
		const std::string txName = Utils::RustText::text(es_battery_picture(mBatteryInfo.level, mBatteryInfo.isCharging, pictures));

		if (mCurrentBatteryTexture != txName)
		{
			mCurrentBatteryTexture = txName;

			if (mCurrentBatteryTexture.empty())
				mBatteryImage = nullptr;
			else
				mBatteryImage = TextureResource::get(mCurrentBatteryTexture, false, true);
		}
	}
}
