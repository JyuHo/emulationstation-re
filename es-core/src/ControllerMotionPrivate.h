#pragma once
#ifndef ES_CORE_CONTROLLER_MOTION_PRIVATE_H
#define ES_CORE_CONTROLLER_MOTION_PRIVATE_H

#include "ControllerMotionInternal.h"

#include <vector>

// The state of ControllerMotion and the functions that the separate source files share.
struct ControllerMotion::Private
{
	std::vector<MotionSource> sources;
	bool initialized = false;
	bool navigationSuspended = false;
	EsMotionCollector* collector = nullptr;
	MotionCalibrationStatus status{};
	EsTiltNavigator* navigator = nullptr;
};

class InputConfig;
class Window;

// ControllerMotionInput.cpp: sends a direction as the input that the pad has mapped for it.
bool sendTiltDirection(Window* window, InputConfig* config, int direction, bool pressed);

#endif   // ES_CORE_CONTROLLER_MOTION_PRIVATE_H
