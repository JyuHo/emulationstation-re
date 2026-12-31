#include "guis/GuiGyroCalibration.h"

#include "ControllerMotion.h"
#include "LocaleES.h"
#include "PowerSaver.h"
#include "ThemeData.h"
#include "Window.h"
#include "components/ComponentList.h"
#include "components/OptionListComponent.h"
#include "components/TextComponent.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
	constexpr float RAD_TO_DEG = 57.29577951308232f;
	constexpr float GRAVITY = 9.80665f;

	std::shared_ptr<TextComponent> makeValue(Window* window, float width, const std::string& text = "")
	{
		const auto theme = ThemeData::getMenuTheme();
		auto value = std::make_shared<TextComponent>(window, text, theme->Text.font, theme->Text.color, ALIGN_RIGHT);
		value->setSize(width, 0);
		return value;
	}

	// The room left for the values once the longest label fits, so they stay inside the menu when they change.
	float valueWidth(float menuWidth)
	{
		const auto font = ThemeData::getMenuTheme()->Text.font;
		float label = 0;
		for (const std::string& name : { _("CONTROLLER"), _("CALIBRATION"), _("GYROSCOPE (DEG/S)"), _("ACCELEROMETER (G)"), _("TILT (RIGHT / DOWN)") })
			label = std::max(label, font->sizeText(Utils::String::toUpper(name)).x());
		return std::max(0.0f, menuWidth - COMPONENT_LIST_ROW_PADDING - label - 12.0f);
	}

	void setText(const std::shared_ptr<TextComponent>& text, const std::string& value)
	{
		if (text && text->getText() != value)
			text->setText(value);
	}

	const MotionPad* findPad(const std::vector<MotionPad>& pads, int deviceId)
	{
		auto found = std::find_if(pads.begin(), pads.end(), [deviceId](const MotionPad& pad)
		    { return pad.deviceId == deviceId; });
		return found == pads.end() ? nullptr : &*found;
	}
}   // namespace

GuiGyroCalibration::GuiGyroCalibration(Window* window)
    : GuiSettings(window, _("GYROSCOPE CALIBRATION"))
{
	PowerSaver::pause();

	const std::vector<MotionPad> pads = ControllerMotion::getInstance()->getPads();
	if (pads.empty())
	{
		addWithDescription(_("NO CONTROLLER WITH A GYROSCOPE DETECTED."), "", nullptr);
		return;
	}

	const float width = valueWidth(getMenu().getList()->getSize().x());
	mSelectedDeviceId = pads.front().deviceId;
	addGroup(_("MOTION SENSORS"));
	if (pads.size() > 1)
	{
		auto list = std::make_shared<OptionListComponent<int>>(mWindow, _("CONTROLLER"), false);
		for (const MotionPad& pad : pads)
			list->add(pad.name, pad.deviceId, pad.deviceId == mSelectedDeviceId);
		list->setSelectedChangedCallback([this](int deviceId)
		    { selectPad(deviceId); });
		addWithLabel(_("CONTROLLER"), list);
	}
	else
		addWithLabel(_("CONTROLLER"), makeValue(mWindow, width, pads.front().name));

	mStatusValue = makeValue(mWindow, width);
	addWithLabel(_("CALIBRATION"), mStatusValue);
	addWithDescription(_("INSTRUCTIONS"), _("PLACE THE CONTROLLER FLAT AND STILL, THEN PRESS CALIBRATE."), nullptr);
	mGyroValue = makeValue(mWindow, width);
	addWithLabel(_("GYROSCOPE (DEG/S)"), mGyroValue);
	mAccelValue = makeValue(mWindow, width);
	addWithLabel(_("ACCELEROMETER (G)"), mAccelValue);
	mTiltValue = makeValue(mWindow, width);
	addWithLabel(_("TILT (RIGHT / DOWN)"), mTiltValue);

	addEntry(_("CALIBRATE"), false, [this]
	    { startCalibration(); });
	addEntry(_("RESET CALIBRATION"), false, [this]
	    { resetCalibration(); });
	refreshLabels();
}

GuiGyroCalibration::~GuiGyroCalibration()
{
	ControllerMotion::getInstance()->cancelCalibration();
	PowerSaver::resume();
}

void GuiGyroCalibration::selectPad(int deviceId)
{
	if (deviceId == mSelectedDeviceId)
		return;
	ControllerMotion::getInstance()->cancelCalibration();
	mSelectedDeviceId = deviceId;
	mRefreshTimer = 1000;
	refreshLabels();
}

void GuiGyroCalibration::startCalibration()
{
	if (!ControllerMotion::getInstance()->startCalibration(mSelectedDeviceId))
		return;
	mRefreshTimer = 1000;
	refreshLabels();
}

void GuiGyroCalibration::resetCalibration()
{
	auto* motion = ControllerMotion::getInstance();
	motion->cancelCalibration();
	if (!motion->resetCalibration(mSelectedDeviceId))
	{
		mWindow->displayNotificationMessage(_("AN ERROR OCCURRED"));
		return;
	}
	mRefreshTimer = 1000;
	refreshLabels();
}

std::string GuiGyroCalibration::statusText(const MotionPad* pad) const
{
	const MotionCalibrationStatus status = ControllerMotion::getInstance()->getCalibrationStatus();
	if (status.deviceId == mSelectedDeviceId)
	{
		if (status.stage == MotionCalibrationStage::Running)
		{
			const int percent = status.target > 0 ? (status.samples * 100) / status.target : 0;
			char buffer[64];
			std::snprintf(buffer, sizeof(buffer), _("CALIBRATING %d%%").c_str(), std::min(percent, 100));
			return buffer;
		}
		if (status.stage == MotionCalibrationStage::Unstable)
			return _("CONTROLLER MOVED, TRY AGAIN");
		if (status.stage == MotionCalibrationStage::Failed)
			return _("CALIBRATION FAILED");
	}
	return pad != nullptr && pad->calibrated ? _("CALIBRATED") : _("NOT CALIBRATED");
}

void GuiGyroCalibration::refreshLabels()
{
	const auto pads = ControllerMotion::getInstance()->getPads();
	const MotionPad* pad = findPad(pads, mSelectedDeviceId);
	setText(mStatusValue, statusText(pad));

	EsMotionSample sample{};
	if (!ControllerMotion::getInstance()->liveSample(mSelectedDeviceId, &sample))
	{
		setText(mGyroValue, "-");
		setText(mAccelValue, "-");
		setText(mTiltValue, pad != nullptr && pad->calibrated ? "" : _("NOT CALIBRATED"));
		return;
	}

	char gyro[128];
	std::snprintf(gyro, sizeof(gyro), "X %+.1f  Y %+.1f  Z %+.1f", sample.gyro.x * RAD_TO_DEG, sample.gyro.y * RAD_TO_DEG, sample.gyro.z * RAD_TO_DEG);
	setText(mGyroValue, gyro);

	char accel[128];
	std::snprintf(accel, sizeof(accel), "X %+.2f  Y %+.2f  Z %+.2f", sample.accel.x / GRAVITY, sample.accel.y / GRAVITY, sample.accel.z / GRAVITY);
	setText(mAccelValue, accel);

	EsMotionTilt tilt{};
	if (ControllerMotion::getInstance()->liveTilt(mSelectedDeviceId, &tilt))
	{
		char text[128];
		std::snprintf(text, sizeof(text), _("RIGHT %+.1f  DOWN %+.1f").c_str(), tilt.right, tilt.down);
		setText(mTiltValue, text);
	}
	else
		setText(mTiltValue, _("NOT CALIBRATED"));
}

void GuiGyroCalibration::update(int deltaTime)
{
	GuiSettings::update(deltaTime);
	mRefreshTimer += deltaTime;
	if (mRefreshTimer < 100)
		return;

	mRefreshTimer = 0;
	refreshLabels();
}
