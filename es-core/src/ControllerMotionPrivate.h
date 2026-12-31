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
	EsMotionCollector* collector = nullptr;
	MotionCalibrationStatus status{};
};

#endif   // ES_CORE_CONTROLLER_MOTION_PRIVATE_H
