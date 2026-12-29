#pragma once
#ifndef ES_CORE_CONTROLLER_MOTION_H
#define ES_CORE_CONTROLLER_MOTION_H

#include "ControllerMotionTypes.h"
#include "InputManager.h"

#include <memory>
#include <string>
#include <vector>

class Window;
struct MotionSource;

// The motion sensors of the pads: live readings, calibration, and the tilt that the menus can follow.
// The calculations and the file format are in Rust (rust/es-utils/src/motion.rs).
class ControllerMotion : public IJoystickChangedEvent
{
  public:
	static ControllerMotion* getInstance();

	void init();
	void deinit();
	void update(Window* window, int deltaTime);
	void onJoystickChanged() override;

	std::vector<MotionPad> getPads() const;
	bool startCalibration(int deviceId);
	void cancelCalibration();
	MotionCalibrationStatus getCalibrationStatus() const;
	bool resetCalibration(int deviceId);

	// The calibration page hides the menus from the tilt while it shows the readings.
	void setNavigationSuspended(bool suspended);
	bool isNavigationSuspended() const;

	bool liveSample(int deviceId, EsMotionSample* out) const;
	bool liveTilt(int deviceId, EsMotionTilt* out) const;

	static std::string configPath();

  private:
	ControllerMotion();
	~ControllerMotion();

	void rebuildSources();
	void closeSources();
	void finishCalibration(MotionSource& source);
	void cancelCollector();
	void updateTilt(Window* window, int deltaTime);

	struct Private;
	std::unique_ptr<Private> mPrivate;

	static ControllerMotion* sInstance;
};

#endif   // ES_CORE_CONTROLLER_MOTION_H
