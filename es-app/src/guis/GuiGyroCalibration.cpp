#include "guis/GuiGyroCalibration.h"

#include "ControllerMotion.h"
#include "LocaleES.h"
#include "PowerSaver.h"
#include "ThemeData.h"
#include "Window.h"
#include "components/ComponentList.h"
#include "components/OptionListComponent.h"
#include "components/TextComponent.h"
#include "es_rust_motion.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <vector>

namespace
{
	std::string motionText(EsMotionPiece piece)
	{
		const std::string words = Utils::RustText::text(piece.text);
		return piece.isTranslated ? _(words.c_str()) : words;
	}

	void sayMotion(void* out, EsMotionPiece piece)
	{
		static_cast<std::string*>(out)->append(motionText(piece));
	}

	float measureMotionLabel(void* context, EsMotionPiece piece)
	{
		auto& font = *static_cast<Font*>(context);
		return font.sizeText(Utils::String::toUpper(motionText(piece))).x();
	}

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
		return es_motion_value_width(menuWidth, font.get(), measureMotionLabel);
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
	const EsMotionStatus input = { mSelectedDeviceId, status.deviceId, static_cast<uint8_t>(status.stage), status.samples, status.target, pad != nullptr && pad->calibrated };
	const std::string calibrating = _("CALIBRATING %d%%");
	std::string text;
	es_motion_status_text(&input, Utils::RustText::view(calibrating), &text, sayMotion);
	return text;
}

void GuiGyroCalibration::refreshLabels()
{
	const auto pads = ControllerMotion::getInstance()->getPads();
	const MotionPad* pad = findPad(pads, mSelectedDeviceId);
	setText(mStatusValue, statusText(pad));

	EsMotionSample sample{};
	const bool hasSample = ControllerMotion::getInstance()->liveSample(mSelectedDeviceId, &sample);
	std::string text;
	es_motion_gyro_text(hasSample, &sample, &text, Utils::RustText::append);
	setText(mGyroValue, text);

	text.clear();
	es_motion_accel_text(hasSample, &sample, &text, Utils::RustText::append);
	setText(mAccelValue, text);

	EsMotionTilt tilt{};
	const bool hasTilt = hasSample && ControllerMotion::getInstance()->liveTilt(mSelectedDeviceId, &tilt);
	const std::string tiltTemplate = _("RIGHT %+.1f  DOWN %+.1f");
	text.clear();
	es_motion_tilt_text(hasSample, hasTilt, pad != nullptr && pad->calibrated, &tilt, Utils::RustText::view(tiltTemplate), &text, sayMotion);
	setText(mTiltValue, text);
}

void GuiGyroCalibration::update(int deltaTime)
{
	GuiSettings::update(deltaTime);
	if (!es_motion_refresh_due(&mRefreshTimer, deltaTime))
		return;

	refreshLabels();
}
