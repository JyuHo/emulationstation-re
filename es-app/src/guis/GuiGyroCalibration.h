#pragma once
#ifndef ES_APP_GUIS_GUI_GYRO_CALIBRATION_H
#define ES_APP_GUIS_GUI_GYRO_CALIBRATION_H

#include "GuiSettings.h"

#include <memory>
#include <string>

class TextComponent;
struct MotionPad;

// Shows the live motion values of a controller and measures its gyroscope zero and its neutral tilt.
class GuiGyroCalibration : public GuiSettings
{
  public:
	explicit GuiGyroCalibration(Window* window);
	~GuiGyroCalibration() override;

	void update(int deltaTime) override;

  private:
	void selectPad(int deviceId);
	void startCalibration();
	void resetCalibration();
	void refreshLabels();
	std::string statusText(const MotionPad* pad) const;

	int mSelectedDeviceId = 0;
	int mRefreshTimer = 0;

	std::shared_ptr<TextComponent> mStatusValue;
	std::shared_ptr<TextComponent> mGyroValue;
	std::shared_ptr<TextComponent> mAccelValue;
	std::shared_ptr<TextComponent> mTiltValue;
};

#endif   // ES_APP_GUIS_GUI_GYRO_CALIBRATION_H
