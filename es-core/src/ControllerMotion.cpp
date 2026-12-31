// The motion sensors of the pads: their sources, their calibration, and the values shown by the menus.
#include "ControllerMotion.h"

#include "ControllerMotionPrivate.h"
#include "InputConfig.h"
#include "Log.h"
#include "Paths.h"
#include "es_rust_motion.h"
#include "es_rust_core_input.h"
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
		if (!es_core_motion_sample_valid(&sample))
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
	mPrivate->state = es_core_motion_new();
}

ControllerMotion::~ControllerMotion()
{
	deinit();
	es_core_motion_free(mPrivate->state);
	mPrivate->state = nullptr;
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
	es_core_motion_rebuild(mPrivate->state);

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

void ControllerMotion::finishCalibration(MotionSource& source, uint8_t result, const EsMotionCalibration& calibration)
{
	if (result != static_cast<uint8_t>(EsMotionCollectorResult::Done))
	{
		LOG(LogWarning) << "ControllerMotion: calibration of " << source.name << " failed (" << static_cast<int>(result) << ")";
		return;
	}

	const std::string file = configPath();
	if (!es_motion_save(Utils::RustText::view(file), Utils::RustText::view(source.guid), Utils::RustText::view(source.name), &calibration))
	{
		es_core_motion_finish_saved(mPrivate->state, false);
		LOG(LogError) << "ControllerMotion: cannot save the calibration of " << source.name << " to " << file;
		return;
	}

	source.calibration = calibration;
	source.calibrated = true;
	es_core_motion_finish_saved(mPrivate->state, true);
	LOG(LogInfo) << "ControllerMotion: calibrated " << source.name;
}

void ControllerMotion::update(int deltaTime)
{
	if (!mPrivate->initialized)
		return;

	for (MotionSource& source : mPrivate->sources)
	{
		if (!readSource(source))
			continue;

		uint8_t result = 0;
		EsMotionCalibration calibration{};
		if (es_core_motion_update(mPrivate->state, source.deviceId, &source.sample, &result, &calibration))
			finishCalibration(source, result, calibration);
	}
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

	es_core_motion_start(mPrivate->state, deviceId);
	return true;
}

void ControllerMotion::cancelCalibration()
{
	es_core_motion_cancel(mPrivate->state);
}

MotionCalibrationStatus ControllerMotion::getCalibrationStatus() const
{
	uint8_t stage = 0;
	int deviceId = 0;
	int samples = 0;
	int target = 0;
	es_core_motion_status(mPrivate->state, &stage, &deviceId, &samples, &target);

	MotionCalibrationStatus status;
	status.stage = static_cast<MotionCalibrationStage>(stage);
	status.deviceId = deviceId;
	status.samples = samples;
	status.target = target;
	return status;
}

bool ControllerMotion::resetCalibration(int deviceId)
{
	MotionSource* source = findSource(mPrivate->sources, deviceId);
	if (source == nullptr)
		return false;

	es_core_motion_drop_collector_for(mPrivate->state, deviceId);

	const std::string file = configPath();
	if (!es_motion_clear(Utils::RustText::view(file), Utils::RustText::view(source->guid), Utils::RustText::view(source->name)))
		return false;

	source->calibrated = false;
	source->calibration = {};
	es_core_motion_clear_status(mPrivate->state, deviceId);
	return true;
}

bool ControllerMotion::liveSample(int deviceId, EsMotionSample* out) const
{
	const MotionSource* source = findSource(mPrivate->sources, deviceId);
	if (source == nullptr || !source->hasSample || out == nullptr)
		return false;

	es_core_motion_live_sample(source->calibrated, &source->calibration, &source->sample, out);
	return true;
}

bool ControllerMotion::liveTilt(int deviceId, EsMotionTilt* out) const
{
	const MotionSource* source = findSource(mPrivate->sources, deviceId);
	if (source == nullptr || out == nullptr)
		return false;

	return es_core_motion_live_tilt(source->calibrated, source->hasSample, &source->calibration, &source->sample, out);
}
