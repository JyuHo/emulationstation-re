#pragma once
#ifndef ES_CORE_CONTROLLER_MOTION_INTERNAL_H
#define ES_CORE_CONTROLLER_MOTION_INTERNAL_H

#include "ControllerMotion.h"

#include <SDL3/SDL_gamepad.h>
#include <cstdint>
#include <string>

// A pad that feeds motion samples to the rest of ES. The Linux backend reads the HID reports directly so the
// sensors work even though the pads are opened through evdev for their buttons.
enum class MotionSourceKind : uint8_t
{
	None,
	SdlGamepad,
	LinuxHidraw,
};

struct MotionSource
{
	MotionSourceKind kind = MotionSourceKind::None;
	int deviceId = 0;
	int deviceIndex = 0;
	std::string name;
	std::string guid;
	std::string path;
	SDL_Gamepad* gamepad = nullptr;
	int hidFd = -1;
	uint16_t vendor = 0;
	uint16_t product = 0;
	EsMotionSample sample{};
	bool hasSample = false;
	EsMotionCalibration calibration{};
	bool calibrated = false;
};

// The Linux backend (ControllerMotionSources.cpp): it opens the hidraw node of the controller and reads its reports.
bool openLinuxMotionSource(MotionSource& source);
bool readLinuxMotionSource(MotionSource& source);

#endif   // ES_CORE_CONTROLLER_MOTION_INTERNAL_H
