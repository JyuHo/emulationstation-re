#pragma once
#ifndef ES_APP_COMPONENTS_CONTROLLERACTIVITY_COMPONENT_H
#define ES_APP_COMPONENTS_CONTROLLERACTIVITY_COMPONENT_H

#include "components/RustComponent.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "utils/Platform.h"
#include "watchers/WatchersManager.h"

#include <string>
#include <vector>

class TextureResource;

// Status strip combining controller load, battery, network and airplane-mode
// indicators. mView is a bitmask of ActivityView values so a theme can enable
// only the sections it needs. It is drawn in Rust: rust/es-utils/src/activity_widget.rs
class ControllerActivityComponent : public RustComponent, IWatcherNotify
{
  public:
	enum ActivityView : unsigned int
	{
		CONTROLLERS = 1,
		BATTERY = 2,
		NETWORK = 4,
		PLANEMODE = 8
	};

	ControllerActivityComponent(Window* window);
	~ControllerActivityComponent() override;

	std::string getThemeTypeName() override
	{
		return "controllerActivity";
	}

	void onSizeChanged() override;
	void onPositionChanged() override;

	// Multiply all pixels in the image by this color when rendering.
	void setColorShift(unsigned int color);

	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;
	bool input(InputConfig* config, Input input) override;

	void applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties) override;

	void setSpacing(float spacing)
	{
		mSpacing = spacing;
	}
	void setHorizontalAlignment(Alignment align)
	{
		mHorizontalAlignment = align;
	}

	void setActivityColor(unsigned int color)
	{
		mActivityColor = color;
	}
	void setHotkeyColor(unsigned int color)
	{
		mHotkeyColor = color;
	}

	bool hasBattery()
	{
		return mBatteryInfo.hasBattery;
	}

	void OnWatcherChanged(IWatcher* component) override;

  protected:
	virtual void init();

	unsigned int mView;

  protected:
	struct BarItem
	{
		std::shared_ptr<TextureResource> picture;
		unsigned int color;
		unsigned char shape;   // 0: none, 1: square, 2: round
		std::string text;      // empty when it has none
	};
	std::vector<BarItem> getItems();
	void addPads(std::vector<BarItem>& items);

	float mSpacing;
	Alignment mHorizontalAlignment;

	unsigned int mColorShift;
	unsigned int mActivityColor;
	unsigned int mHotkeyColor;

  protected:
	// Pads
	std::shared_ptr<TextureResource> mPadTexture;
	std::shared_ptr<TextureResource> mGunTexture;
	std::shared_ptr<TextureResource> mWheelTexture;

	class PlayerPad
	{
	  public:
		PlayerPad()
		{
			reset();
		}

		// index is -1 until a pad is assigned; batteryLevel is -1 when unknown.
		int index;
		bool isWheel;
		int batteryLevel;
		int keyState;
		int timeOut;

		void reset()
		{
			index = -1;
			isWheel = false;
			batteryLevel = -1;
			keyState = 0;
			timeOut = 0;
		}
	};

	PlayerPad mPads[MAX_PLAYERS];

  protected:
	// Network info
	std::shared_ptr<TextureResource> mNetworkImage;
	std::shared_ptr<TextureResource> mPlanemodeImage;
	bool mNetworkConnected;
	bool mPlanemodeEnabled;

  protected:
	// Battery info
	Utils::Platform::BatteryInformation mBatteryInfo;
	Utils::Platform::BatteryInformation mWatchedBatteryInfo;
	bool mBatteryInfoChanged;

	std::shared_ptr<TextureResource> mBatteryImage;
	std::shared_ptr<Font> mBatteryFont;

	std::string mCurrentBatteryTexture;

	void updateBatteryInfo();

	std::string mIncharge;
	std::string mFull;
	std::string mAt75;
	std::string mAt50;
	std::string mAt25;
	std::string mEmpty;
};

#endif   // ES_APP_COMPONENTS_RATING_COMPONENT_H
