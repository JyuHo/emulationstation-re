#include "components/ControllerActivityComponent.h"

#include "resources/TextureResource.h"
#include "utils/StringUtil.h"
#include "ThemeData.h"
#include "InputManager.h"
#include "Settings.h"
#include "utils/Platform.h"
#include "IExternalActivity.h"

#include "watchers/BatteryLevelWatcher.h"
#include "watchers/NetworkStateWatcher.h"

// #define DEVTEST

#define PLAYER_PAD_TIME_MS 150

// Status strip state: controller pads, network/airplane mode and battery text.
// Rendering lives in ControllerActivityComponentRender.cpp and theme parsing in
// ControllerActivityComponentTheme.cpp. Watchers push battery and network
// changes; update() only rebuilds the battery label when the percentage or
// charging state actually changes, which keeps the text cache stable during
// normal frames. Pads that disappear keep their last state for a short timeout
// so the strip does not flicker when a controller reconnects. The theme parser
// may override every icon and color; the defaults only cover missing values.
ControllerActivityComponent::ControllerActivityComponent(Window* window) : GuiComponent(window), mNetworkConnected(false), mPlanemodeEnabled(false), mBatteryTextX(0), mBatteryInfoChanged(false)
{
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
	mBatteryText = nullptr;
	mBatteryTextX = -999;

	mView = CONTROLLERS;

	mColorShift = 0xFFFFFF99;
	mActivityColor = 0xFF3675CA;
	mHotkeyColor = 0x0000FF66;

	mPadTexture = nullptr;
	mGunTexture = nullptr;
	mWheelTexture = nullptr;
	mHorizontalAlignment = ALIGN_LEFT;
	mSpacing = (int)(Renderer::getScreenHeight() / 200.0f);

	float itemSize = Renderer::getScreenHeight() / 100.0f;
	mSize = Vector2f(itemSize * MAX_PLAYERS + mSpacing * (MAX_PLAYERS - 1), itemSize);

	float margin = (int)(Renderer::getScreenHeight() / 280.0f);
	mPosition = Vector3f(margin, Renderer::getScreenHeight() - mSize.y() - margin, 0.0f);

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

	mBatteryText = nullptr;
	mBatteryFont = nullptr;

	for (int idx = 0; idx < MAX_PLAYERS; idx++)
		mPads[idx].batteryText = nullptr;
}

void ControllerActivityComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	mBatteryText = nullptr;
	mBatteryFont = nullptr;

	for (int idx = 0; idx < MAX_PLAYERS; idx++)
		mPads[idx].batteryText = nullptr;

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
					mPads[i].keyState = config->isMappedTo("hotkey", input) ? 2 : 1;
					mPads[i].timeOut = PLAYER_PAD_TIME_MS;
					break;
				}
			}
		}
	}

	return false;
}

void ControllerActivityComponent::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	if (mBatteryInfoChanged)
		updateBatteryInfo();

	if (mView & CONTROLLERS)
	{
		for (int i = 0; i < MAX_PLAYERS; i++)
		{
			PlayerPad& pad = mPads[i];
			if (pad.timeOut == 0)
				continue;

			pad.timeOut -= deltaTime;
			if (pad.timeOut <= 0)
			{
				pad.timeOut = 0;
				pad.keyState = 0;
			}
		}
	}
}

void ControllerActivityComponent::updateBatteryInfo()
{
	mBatteryInfoChanged = false;

	if ((mView & BATTERY) == 0)
	{
		mBatteryInfo.hasBattery = false;
		return;
	}

	auto info = mWatchedBatteryInfo;
	if (info.hasBattery == mBatteryInfo.hasBattery && info.isCharging == mBatteryInfo.isCharging && info.level == mBatteryInfo.level)
		return;

	if (mBatteryInfo.level != info.level)
	{
		mBatteryFont = nullptr;
		mBatteryText = nullptr;
	}

	if (mBatteryInfo.hasBattery != info.hasBattery || mBatteryInfo.isCharging != info.isCharging)
	{
		mBatteryImage = nullptr;
		mCurrentBatteryTexture = "";
	}

	mBatteryInfo = info;

	if (mBatteryInfo.hasBattery)
	{
		std::string txName = mIncharge;

		if (mBatteryInfo.isCharging && !mIncharge.empty())
			txName = mIncharge;
		else if (mBatteryInfo.level > 75 && !mFull.empty())
			txName = mFull;
		else if (mBatteryInfo.level > 50 && !mAt75.empty())
			txName = mAt75;
		else if (mBatteryInfo.level > 25 && !mAt50.empty())
			txName = mAt50;
		else if (mBatteryInfo.level > 5 && !mAt25.empty())
			txName = mAt25;
		else
			txName = mEmpty;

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

Vector2f ControllerActivityComponent::getTextureSize(const std::shared_ptr<TextureResource>& texture)
{
	if (texture == nullptr)
		return Vector2f::Zero();

	auto imageSize = texture->getPhysicalSize();
	if (imageSize.x() == 0 || imageSize.y() == 0)
		return Vector2f::Zero();

	auto mTargetSize = mSize;
	auto textureSize = imageSize;

	Vector2f resizeScale((mTargetSize.x() / imageSize.x()), (mTargetSize.y() / imageSize.y()));
	if (resizeScale.x() < resizeScale.y())
	{
		imageSize[0] *= resizeScale.x();
		imageSize[1] = Math::min(Math::round(imageSize[1] *= resizeScale.x()), mTargetSize.y());
	}
	else
	{
		imageSize[1] = Math::round(imageSize[1] * resizeScale.y());
		imageSize[0] = Math::min((imageSize[1] / textureSize.y()) * textureSize.x(), mTargetSize.x());
	}

	return imageSize;
}

int ControllerActivityComponent::renderTexture(float x, float w, const std::shared_ptr<TextureResource>& texture, unsigned int color)
{
	if (!texture->bind())
		return 0;

	auto sz = getTextureSize(texture);
	if (sz.x() == 0 || sz.y() == 0)
		return 0;

	const unsigned int clr = Renderer::convertColor(color);

	float top = mSize.y() / 2.0f - sz.y() / 2.0f;
	float left = x + w / 2.0f - sz.x() / 2.0f;

	Renderer::Vertex vertices[4];

	vertices[0] = { { left, top }, { 0.0f, 1.0f }, clr };
	vertices[1] = { { left, sz.y() }, { 0.0f, 0.0f }, clr };
	vertices[2] = { { left + sz.x(), top }, { 1.0f, 1.0f }, clr };
	vertices[3] = { { left + sz.x(), sz.y() }, { 1.0f, 0.0f }, clr };

	Renderer::drawTriangleStrips(&vertices[0], 4);
	Renderer::bindTexture(0);

	return w + mSpacing;
}
