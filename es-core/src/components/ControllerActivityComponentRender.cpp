#include "components/ControllerActivityComponent.h"

#include "resources/TextureResource.h"
#include "utils/StringUtil.h"
#include "ThemeData.h"
#include "InputManager.h"
#include "Settings.h"
#include "utils/Platform.h"

// Drawing for the status strip. Each enabled section is positioned from the
// left or right edge according to the theme alignment; battery text uses a
// cached texture until the percentage changes. The render pass walks the pads,
// network icon, airplane-mode icon and battery in that order so overlapping
// theme elements keep a stable stacking order.
void ControllerActivityComponent::render(const Transform4x4f& parentTrans)
{
	if (!isVisible())
		return;

	Transform4x4f trans = parentTrans * getTransform();

	auto rect = Renderer::getScreenRect(trans, mSize);
	if (!Renderer::isVisibleOnScreen(rect))
		return;

	Renderer::setMatrix(trans);

	if (Settings::DebugImage())
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0xFFFF0090, 0xFFFF0090);

	float x = 0;
	float szW = mSize.y();
	float szH = mSize.y();

	int itemsWidth = 0;
	float batteryTextOffset = 0;

	bool showControllerActivity = Settings::ShowControllerActivity();
	bool showControllerBattery = showControllerActivity && Settings::ShowControllerBattery();

	if ((mView & CONTROLLERS) && showControllerActivity)
	{
		auto& playerJoysticks = InputManager::getInstance()->lastKnownPlayersDeviceIndexes();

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
		}

		for (int idx = 0; idx < MAX_PLAYERS; idx++)
		{
			PlayerPad& pad = mPads[idx];
			if (pad.index < 0)
				continue;

			itemsWidth += szW + mSpacing;

			if (showControllerBattery && pad.batteryLevel >= 0)
			{
				if (mBatteryFont == nullptr)
					mBatteryFont = Font::get(szH * (Renderer::isSmallScreen() ? 0.55f : 0.70f), FONT_PATH_REGULAR);

				std::string batteryTextValue = std::to_string(pad.batteryLevel) + "% ";

				auto sz = mBatteryFont->sizeText(batteryTextValue, 1.0);

				if (pad.batteryTextValue != batteryTextValue)
					pad.batteryText = nullptr;

				pad.batteryTextValue = batteryTextValue;
				pad.batteryTextSize = sz.x();

				itemsWidth += sz.x() + mSpacing;
				batteryTextOffset = mSize.y() / 2.0f - sz.y() / 2.0f;
			}
		}

		auto guns = InputManager::getInstance()->getGuns();
		for (int idx = 0; idx < (int)guns.size(); idx++)
			if (!guns[idx]->isMouse())
				itemsWidth += szW + mSpacing;
	}

	if (Settings::ShowNetworkIndicator())
	{
		if ((mView & PLANEMODE) && mPlanemodeEnabled && mPlanemodeImage != nullptr)
			itemsWidth += szW + mSpacing;   // getTextureSize(mPlanemodeImage).x()
		else if ((mView & NETWORK) && mNetworkConnected && mNetworkImage != nullptr)
			itemsWidth += szW + mSpacing;   // getTextureSize(mNetworkImage).x()
	}

	auto batteryText = std::to_string(mBatteryInfo.level) + "%";

	if ((mView & BATTERY) && mBatteryInfo.hasBattery && mBatteryImage != nullptr && !Settings::getInstance()->getString("ShowBattery").empty())
	{
		itemsWidth += szW + mSpacing;
		// itemsWidth += getTextureSize(mBatteryImage).x() + mSpacing;

		if (Settings::getInstance()->getString("ShowBattery") == "text")
		{
			if (mBatteryFont == nullptr)
				mBatteryFont = Font::get(szH * (Renderer::isSmallScreen() ? 0.55f : 0.70f), FONT_PATH_REGULAR);

			auto sz = mBatteryFont->sizeText(batteryText, 1.0);
			itemsWidth += sz.x() + mSpacing;
			batteryTextOffset = mSize.y() / 2.0f - sz.y() / 2.0f;
		}
	}

	if (mHorizontalAlignment == ALIGN_CENTER)
		x = mSize.x() / 2.0f - itemsWidth / 2.0f;
	else if (mHorizontalAlignment == ALIGN_RIGHT)
		x = mSize.x() - itemsWidth;

	if ((mView & CONTROLLERS) && showControllerActivity)
	{
		for (int idx = 0; idx < MAX_PLAYERS; idx++)
		{
			auto pad = mPads[idx];
			if (pad.index < 0)
				continue;

			unsigned int padcolor = mColorShift;
			if (pad.keyState == 1)
				padcolor = mActivityColor;
			else if (pad.keyState == 2)
				padcolor = mHotkeyColor;

			if (pad.isWheel)
			{
				if (mWheelTexture && mWheelTexture->bind())
					x += renderTexture(x, szW, mWheelTexture, padcolor);
				else
				{
					Renderer::drawRoundRect(x, 0.0f, szW, szH, szW / 2.0, padcolor);
					x += szW + mSpacing;
				}
			}
			else
			{
				if (mPadTexture && mPadTexture->bind())
					x += renderTexture(x, szW, mPadTexture, padcolor);
				else
				{
					Renderer::drawRect(x, 0.0f, szW, szH, padcolor);
					x += szW + mSpacing;
				}
			}

			if (showControllerBattery && pad.batteryLevel >= 0 && mBatteryFont != nullptr)
			{
				// The pads move when another one comes or goes
				if (mPads[idx].batteryText == nullptr || mPads[idx].batteryTextX != x)
				{
					mPads[idx].batteryTextX = x;
					mPads[idx].batteryText = std::unique_ptr<TextCache>(mBatteryFont->buildTextCache(pad.batteryTextValue, Vector2f(x, batteryTextOffset), mColorShift, mSize.x(), Alignment::ALIGN_LEFT, 1.0f));
				}

				mPads[idx].batteryText->setColor(padcolor);
				mBatteryFont->renderTextCache(mPads[idx].batteryText.get());
				x += pad.batteryTextSize + mSpacing;
			}
			else
				mPads[idx].batteryText = nullptr;
		}

		auto guns = InputManager::getInstance()->getGuns();
		for (int idx = 0; idx < (int)guns.size(); idx++)
		{
			Gun* gun = guns[idx];
			if (gun->isMouse())
				continue;

			unsigned int gunColor = gun->isLButtonDown() || gun->isRButtonDown() ? mActivityColor : mColorShift;

			if (mGunTexture && mGunTexture->bind())
				x += renderTexture(x, szW, mGunTexture, gunColor);
			else
			{
				Renderer::drawRect(x, 0.0f, szW, szH, gunColor);
				x += szW + mSpacing;
			}
		}
	}

	if (Settings::ShowNetworkIndicator())
	{
		if ((mView & PLANEMODE) && mPlanemodeEnabled && mPlanemodeImage != nullptr)
			x += renderTexture(x, szW, mPlanemodeImage, mColorShift);
		else if ((mView & NETWORK) && mNetworkConnected && mNetworkImage != nullptr)
			x += renderTexture(x, szW, mNetworkImage, mColorShift);
	}

	if ((mView & BATTERY) && mBatteryInfo.hasBattery && mBatteryImage != nullptr && !Settings::getInstance()->getString("ShowBattery").empty())
	{
		x += renderTexture(x, szW, mBatteryImage, mColorShift);

		if (mBatteryFont != nullptr && Settings::getInstance()->getString("ShowBattery") == "text")
		{
			if (mBatteryText == nullptr || mBatteryTextX != x)
			{
				mBatteryTextX = x;
				mBatteryText = std::unique_ptr<TextCache>(mBatteryFont->buildTextCache(batteryText, Vector2f(x, batteryTextOffset), mColorShift, mSize.x(), Alignment::ALIGN_LEFT, 1.0f));
			}

			mBatteryFont->renderTextCache(mBatteryText.get());
		}
	}

	renderChildren(trans);
}
