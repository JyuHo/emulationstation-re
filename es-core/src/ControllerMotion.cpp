// The motion sensors of the pads: their sources, their calibration, and the values shown by the menus.
#include "ControllerMotion.h"

#include "ControllerMotionPrivate.h"
#include "InputConfig.h"
#include "Log.h"
#include "Paths.h"
#include "es_rust_motion.h"
#include "utils/RustText.h"

#include <SDL3/SDL_gamepad.h>
#include <algorithm>
#include <cmath>
#include <utility>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace
{
	constexpr int CALIBRATION_SAMPLES = 90;

	bool isReading(const EsMotionSample& sample)
	{
		const bool finite = std::isfinite(sample.gyro.x) && std::isfinite(sample.gyro.y) && std::isfinite(sample.gyro.z) &&
		    std::isfinite(sample.accel.x) && std::isfinite(sample.accel.y) && std::isfinite(sample.accel.z);
		if (!finite)
			return false;

		const float gravity = std::sqrt(sample.accel.x * sample.accel.x + sample.accel.y * sample.accel.y + sample.accel.z * sample.accel.z);
		return gravity >= 1.0f && gravity <= 30.0f;
	}

	bool openSdlSource(MotionSource& source)
	{
		const SDL_JoystickID id = static_cast<SDL_JoystickID>(source.deviceId);
		if (!SDL_IsGamepad(id))
			return false;

		SDL_Gamepad* gamepad = SDL_OpenGamepad(id);
		if (gamepad == nullptr)
			return false;

		const bool hasGyro = SDL_GamepadHasSensor(gamepad, SDL_SENSOR_GYRO);
		const bool hasAccel = SDL_GamepadHasSensor(gamepad, SDL_SENSOR_ACCEL);
		if (!hasGyro || !hasAccel || !SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_GYRO, true) ||
		    !SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_ACCEL, true))
		{
			SDL_CloseGamepad(gamepad);
			return false;
		}

		source.kind = MotionSourceKind::SdlGamepad;
		source.gamepad = gamepad;
		return true;
	}

	bool readSdlSource(MotionSource& source)
	{
		float gyro[3] = {};
		float accel[3] = {};
		if (!SDL_GetGamepadSensorData(source.gamepad, SDL_SENSOR_GYRO, gyro, 3) ||
		    !SDL_GetGamepadSensorData(source.gamepad, SDL_SENSOR_ACCEL, accel, 3))
			return false;

		const EsMotionSample sample = { { gyro[0], gyro[1], gyro[2] }, { accel[0], accel[1], accel[2] } };
		if (!isReading(sample))
			return false;

		source.sample = sample;
		source.hasSample = true;
		return true;
	}

	bool readSource(MotionSource& source)
	{
		if (source.kind == MotionSourceKind::SdlGamepad)
			return readSdlSource(source);
		if (source.kind == MotionSourceKind::LinuxHidraw)
			return readLinuxMotionSource(source);
		return false;
	}

	void closeFile(int& fd)
	{
		if (fd < 0)
			return;
#ifdef _WIN32
		_close(fd);
#else
		close(fd);
#endif
		fd = -1;
	}

	MotionSource* findSource(std::vector<MotionSource>& sources, int deviceId)
	{
		auto found = std::find_if(sources.begin(), sources.end(), [deviceId](const MotionSource& source)
		    { return source.deviceId == deviceId; });
		return found == sources.end() ? nullptr : &*found;
	}

	const MotionSource* findSource(const std::vector<MotionSource>& sources, int deviceId)
	{
		auto found = std::find_if(sources.begin(), sources.end(), [deviceId](const MotionSource& source)
		    { return source.deviceId == deviceId; });
		return found == sources.end() ? nullptr : &*found;
	}
}   // namespace

ControllerMotion* ControllerMotion::sInstance = nullptr;

ControllerMotion* ControllerMotion::getInstance()
{
	if (sInstance == nullptr)
		sInstance = new ControllerMotion();
	return sInstance;
}

ControllerMotion::ControllerMotion()
    : mPrivate(std::make_unique<Private>())
{
	mPrivate->navigator = es_tilt_navigator_new();
}

ControllerMotion::~ControllerMotion()
{
	deinit();
	if (mPrivate->navigator != nullptr)
	{
		es_tilt_navigator_free(mPrivate->navigator);
		mPrivate->navigator = nullptr;
	}
}

std::string ControllerMotion::configPath()
{
	return Paths::getConfigPath() + "/es_motion.cfg";
}

void ControllerMotion::init()
{
	if (mPrivate->initialized)
		return;

	mPrivate->initialized = true;
	InputManager::joystickChanged += this;
	rebuildSources();
}

void ControllerMotion::deinit()
{
	if (!mPrivate->initialized)
		return;

	InputManager::joystickChanged -= this;
	cancelCalibration();
	es_tilt_navigator_reset(mPrivate->navigator);
	closeSources();
	mPrivate->initialized = false;
}

void ControllerMotion::closeSources()
{
	for (MotionSource& source : mPrivate->sources)
	{
		if (source.gamepad != nullptr)
		{
			SDL_CloseGamepad(source.gamepad);
			source.gamepad = nullptr;
		}
		closeFile(source.hidFd);
	}
	mPrivate->sources.clear();
}

void ControllerMotion::rebuildSources()
{
	const bool wasCalibrating = mPrivate->collector != nullptr && mPrivate->status.stage == MotionCalibrationStage::Running;
	cancelCollector();
	if (wasCalibrating)
	{
		mPrivate->status.stage = MotionCalibrationStage::Failed;
		mPrivate->status.samples = 0;
	}

	closeSources();

	const std::string file = configPath();
	for (InputConfig* config : InputManager::getInstance()->getJoystickConfigs())
	{
		MotionSource source;
		source.deviceId = config->getDeviceId();
		source.deviceIndex = config->getDeviceIndex();
		source.name = config->getDeviceName();
		source.guid = config->getDeviceGUIDString();
		source.path = config->getDevicePath();

		if (!openSdlSource(source) && !openLinuxMotionSource(source))
			continue;

		EsMotionCalibration calibration{};
		if (es_motion_load(Utils::RustText::view(file), Utils::RustText::view(source.guid), Utils::RustText::view(source.name), &calibration) &&
		    es_motion_calibration_valid(&calibration))
		{
			source.calibration = calibration;
			source.calibrated = true;
		}

		LOG(LogInfo) << "ControllerMotion: motion sensors found on " << source.name << " (GUID: " << source.guid << ")";
		mPrivate->sources.push_back(std::move(source));
	}
}

void ControllerMotion::onJoystickChanged()
{
	if (mPrivate->initialized)
		rebuildSources();
}

void ControllerMotion::cancelCollector()
{
	if (mPrivate->collector != nullptr)
	{
		es_motion_collector_free(mPrivate->collector);
		mPrivate->collector = nullptr;
	}
}

void ControllerMotion::finishCalibration(MotionSource& source)
{
	EsMotionCalibration calibration{};
	const int samples = es_motion_collector_count(mPrivate->collector);
	const int target = es_motion_collector_target(mPrivate->collector);
	const EsMotionCollectorResult result = es_motion_collector_finish(mPrivate->collector, &calibration);
	cancelCollector();

	mPrivate->status.samples = samples;
	mPrivate->status.target = target;
	if (result != EsMotionCollectorResult::Done)
	{
		mPrivate->status.stage = result == EsMotionCollectorResult::Unstable ? MotionCalibrationStage::Unstable : MotionCalibrationStage::Failed;
		LOG(LogWarning) << "ControllerMotion: calibration of " << source.name << " failed (" << static_cast<int>(result) << ")";
		return;
	}

	const std::string file = configPath();
	if (!es_motion_save(Utils::RustText::view(file), Utils::RustText::view(source.guid), Utils::RustText::view(source.name), &calibration))
	{
		mPrivate->status.stage = MotionCalibrationStage::Failed;
		LOG(LogError) << "ControllerMotion: cannot save the calibration of " << source.name << " to " << file;
		return;
	}

	source.calibration = calibration;
	source.calibrated = true;
	mPrivate->status.stage = MotionCalibrationStage::Done;
	LOG(LogInfo) << "ControllerMotion: calibrated " << source.name;
}

void ControllerMotion::update(Window* window, int deltaTime)
{
	if (!mPrivate->initialized)
		return;

	for (MotionSource& source : mPrivate->sources)
	{
		if (!readSource(source))
			continue;

		if (mPrivate->collector == nullptr || source.deviceId != mPrivate->status.deviceId)
			continue;

		if (es_motion_collector_add(mPrivate->collector, &source.sample))
			finishCalibration(source);
		else
			mPrivate->status.samples = es_motion_collector_count(mPrivate->collector);
	}

	updateTilt(window, deltaTime);
}

std::vector<MotionPad> ControllerMotion::getPads() const
{
	std::vector<MotionPad> pads;
	pads.reserve(mPrivate->sources.size());
	for (const MotionSource& source : mPrivate->sources)
	{
		MotionPad pad;
		pad.deviceId = source.deviceId;
		pad.deviceIndex = source.deviceIndex;
		pad.name = source.name;
		pad.guid = source.guid;
		pad.path = source.path;
		pad.hasSample = source.hasSample;
		pad.sample = source.sample;
		pad.calibrated = source.calibrated;
		pads.push_back(std::move(pad));
	}
	return pads;
}

bool ControllerMotion::startCalibration(int deviceId)
{
	if (!mPrivate->initialized)
		init();
	if (findSource(mPrivate->sources, deviceId) == nullptr)
		return false;

	cancelCollector();
	mPrivate->collector = es_motion_collector_new(CALIBRATION_SAMPLES);
	mPrivate->status.deviceId = deviceId;
	mPrivate->status.samples = 0;
	mPrivate->status.target = CALIBRATION_SAMPLES;
	mPrivate->status.stage = MotionCalibrationStage::Running;
	return true;
}

void ControllerMotion::cancelCalibration()
{
	const bool wasRunning = mPrivate->status.stage == MotionCalibrationStage::Running;
	cancelCollector();
	if (wasRunning)
		mPrivate->status = {};
}

MotionCalibrationStatus ControllerMotion::getCalibrationStatus() const
{
	return mPrivate->status;
}

bool ControllerMotion::resetCalibration(int deviceId)
{
	MotionSource* source = findSource(mPrivate->sources, deviceId);
	if (source == nullptr)
		return false;

	if (mPrivate->status.deviceId == deviceId && mPrivate->status.stage == MotionCalibrationStage::Running)
		cancelCollector();

	const std::string file = configPath();
	if (!es_motion_clear(Utils::RustText::view(file), Utils::RustText::view(source->guid), Utils::RustText::view(source->name)))
		return false;

	source->calibrated = false;
	source->calibration = {};
	if (mPrivate->status.deviceId == deviceId)
		mPrivate->status = {};
	return true;
}

void ControllerMotion::setNavigationSuspended(bool suspended)
{
	mPrivate->navigationSuspended = suspended;
}

bool ControllerMotion::isNavigationSuspended() const
{
	return mPrivate->navigationSuspended;
}

bool ControllerMotion::liveSample(int deviceId, EsMotionSample* out) const
{
	const MotionSource* source = findSource(mPrivate->sources, deviceId);
	if (source == nullptr || !source->hasSample || out == nullptr)
		return false;

	if (source->calibrated)
		es_motion_apply(&source->calibration, &source->sample, out);
	else
		*out = source->sample;
	return true;
}

bool ControllerMotion::liveTilt(int deviceId, EsMotionTilt* out) const
{
	const MotionSource* source = findSource(mPrivate->sources, deviceId);
	if (source == nullptr || !source->calibrated || !source->hasSample || out == nullptr)
		return false;

	return es_motion_tilt(&source->calibration, &source->sample, out);
}
