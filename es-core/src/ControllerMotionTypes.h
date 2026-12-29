#pragma once
#ifndef ES_CORE_CONTROLLER_MOTION_TYPES_H
#define ES_CORE_CONTROLLER_MOTION_TYPES_H

#include "es_rust_motion.h"

#include <cstdint>
#include <string>

// A pad with motion sensors that ES can read.
struct MotionPad
{
	int deviceId = 0;
	int deviceIndex = 0;
	std::string name;
	std::string guid;
	std::string path;
	bool hasSample = false;
	EsMotionSample sample{};
	bool calibrated = false;
};

enum class MotionCalibrationStage : uint8_t
{
	Idle,
	Running,
	Done,
	Unstable,
	Failed,
};

struct MotionCalibrationStatus
{
	MotionCalibrationStage stage = MotionCalibrationStage::Idle;
	int deviceId = 0;
	int samples = 0;
	int target = 0;
};

#endif   // ES_CORE_CONTROLLER_MOTION_TYPES_H
