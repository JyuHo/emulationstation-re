#pragma once
#ifndef ES_RUST_MOTION_H
#define ES_RUST_MOTION_H

// Part of es_rust.h: the motion sensors of the pads and their calibration (es-utils/src/motion.rs).

#include "es_rust_text.h"

extern "C"
{
	enum class EsMotionSensorKind : uint8_t
	{
		None = 0,
		Ds4,
		Ds5,
		Switch,
		SwitchRight,
	};

	struct EsMotionVec3
	{
		float x, y, z;
	};

	struct EsMotionSample
	{
		EsMotionVec3 gyro;    // radians per second
		EsMotionVec3 accel;   // metres per second squared
	};

	struct EsMotionCalibration
	{
		EsMotionVec3 gyroBias;
		EsMotionVec3 accelNeutral;   // unit vector of gravity when the pad is flat
	};

	struct EsMotionTilt
	{
		float right;   // degrees
		float down;    // degrees
	};

	enum class EsMotionCollectorResult : uint8_t
	{
		Done = 0,
		NoSamples,
		Unstable,
		BadSensor,
	};

	struct EsMotionCollector;

	struct EsTiltEvents
	{
		int32_t release;
		int32_t press;
	};

	struct EsTiltNavigator;

	EsMotionSensorKind es_motion_sensor_kind(uint16_t vendor, uint16_t product);
	bool es_motion_parse_report(uint16_t vendor, uint16_t product, const uint8_t* data, size_t length, EsMotionSample* out);
	bool es_motion_calibration_valid(const EsMotionCalibration* calibration);
	void es_motion_apply(const EsMotionCalibration* calibration, const EsMotionSample* sample, EsMotionSample* out);
	bool es_motion_tilt(const EsMotionCalibration* calibration, const EsMotionSample* sample, EsMotionTilt* out);

	EsTiltNavigator* es_tilt_navigator_new(void);
	void es_tilt_navigator_free(EsTiltNavigator* navigator);
	EsTiltEvents es_tilt_navigator_update(EsTiltNavigator* navigator, int32_t deltaTime, bool hasTilt, float right, float down, EsText sensitivity, EsText speed, bool enabled);
	int32_t es_tilt_navigator_reset(EsTiltNavigator* navigator);

	EsMotionCollector* es_motion_collector_new(int32_t target);
	void es_motion_collector_free(EsMotionCollector* collector);
	bool es_motion_collector_add(EsMotionCollector* collector, const EsMotionSample* sample);
	int32_t es_motion_collector_count(const EsMotionCollector* collector);
	int32_t es_motion_collector_target(const EsMotionCollector* collector);
	EsMotionCollectorResult es_motion_collector_finish(const EsMotionCollector* collector, EsMotionCalibration* out);

	bool es_motion_load(EsText path, EsText guid, EsText name, EsMotionCalibration* out);
	bool es_motion_save(EsText path, EsText guid, EsText name, const EsMotionCalibration* calibration);
	bool es_motion_clear(EsText path, EsText guid, EsText name);
}

#endif   // ES_RUST_MOTION_H
