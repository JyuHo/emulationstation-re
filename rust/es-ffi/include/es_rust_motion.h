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

	EsMotionSensorKind es_motion_sensor_kind(uint16_t vendor, uint16_t product);
	bool es_motion_parse_report(uint16_t vendor, uint16_t product, const uint8_t* data, size_t length, EsMotionSample* out);
	bool es_motion_calibration_valid(const EsMotionCalibration* calibration);
	void es_motion_apply(const EsMotionCalibration* calibration, const EsMotionSample* sample, EsMotionSample* out);
	bool es_motion_tilt(const EsMotionCalibration* calibration, const EsMotionSample* sample, EsMotionTilt* out);


	EsMotionCollector* es_motion_collector_new(int32_t target);
	void es_motion_collector_free(EsMotionCollector* collector);
	bool es_motion_collector_add(EsMotionCollector* collector, const EsMotionSample* sample);
	int32_t es_motion_collector_count(const EsMotionCollector* collector);
	int32_t es_motion_collector_target(const EsMotionCollector* collector);
	EsMotionCollectorResult es_motion_collector_finish(const EsMotionCollector* collector, EsMotionCalibration* out);

	bool es_motion_load(EsText path, EsText guid, EsText name, EsMotionCalibration* out);
	bool es_motion_save(EsText path, EsText guid, EsText name, const EsMotionCalibration* calibration);
	bool es_motion_clear(EsText path, EsText guid, EsText name);
	// The calibration page: the texts of its rows and the width left for its values
	struct EsMotionPiece
	{
		EsText text;
		bool isTranslated;
	};
	typedef void (*EsMotionSay)(void* context, EsMotionPiece piece);
	typedef float (*EsMotionMeasure)(void* context, EsMotionPiece label);
	float es_motion_value_width(float menuWidth, void* context, EsMotionMeasure measure);
	struct EsMotionStatus
	{
		int32_t selectedDevice;
		int32_t statusDevice;
		uint8_t stage;   // MotionCalibrationStage: 0 idle, 1 running, 2 done, 3 unstable, 4 failed
		int32_t samples;
		int32_t target;
		bool calibrated;
	};
	void es_motion_status_text(const EsMotionStatus* status, EsText calibratingTemplate, void* context, EsMotionSay say);
	void es_motion_gyro_text(bool hasSample, const EsMotionSample* sample, void* out, EsAppend append);
	void es_motion_accel_text(bool hasSample, const EsMotionSample* sample, void* out, EsAppend append);
	void es_motion_tilt_text(bool hasSample, bool hasTilt, bool calibrated, const EsMotionTilt* tilt, EsText textTemplate, void* context, EsMotionSay say);
	bool es_motion_refresh_due(int32_t* timer, int32_t delta);

}

#endif   // ES_RUST_MOTION_H
