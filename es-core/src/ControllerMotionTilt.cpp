// The menus follow the tilt of the first player's pad, once its calibration has measured its neutral position.
#include "ControllerMotionPrivate.h"

#include "InputManager.h"
#include "Settings.h"
#include "Window.h"
#include "es_rust_motion.h"
#include "utils/RustText.h"

#include <string>

namespace
{
	const MotionSource* playerOneSource(const std::vector<MotionSource>& sources)
	{
		const auto& players = InputManager::getInstance()->lastKnownPlayersDeviceIndexes();
		const auto found = players.find(0);
		if (found == players.cend())
			return nullptr;

		const int index = found->second.index;
		for (const MotionSource& source : sources)
			if (source.deviceIndex == index)
				return &source;
		return nullptr;
	}
}   // namespace

void ControllerMotion::updateTilt(Window* window, int deltaTime)
{
	if (window == nullptr)
		return;
	if (window->isScreenSaverActive())
	{
		es_tilt_navigator_reset(mPrivate->navigator);
		return;
	}

	const MotionSource* source = playerOneSource(mPrivate->sources);
	InputConfig* config = source == nullptr ? nullptr : InputManager::getInstance()->getInputConfigByDevice(source->deviceId);
	const bool enabled = !mPrivate->navigationSuspended && config != nullptr && Settings::getInstance()->getBool("TiltNavigation");

	bool hasTilt = false;
	EsMotionTilt tilt{};
	if (source != nullptr && source->calibrated && source->hasSample)
		hasTilt = es_motion_tilt(&source->calibration, &source->sample, &tilt);

	const std::string sensitivity = Settings::getInstance()->getString("TiltNavigationSensitivity");
	const std::string speed = Settings::getInstance()->getString("TiltNavigationSpeed");
	const EsTiltEvents events = es_tilt_navigator_update(mPrivate->navigator, deltaTime, hasTilt, tilt.right, tilt.down,
	    Utils::RustText::view(sensitivity), Utils::RustText::view(speed), enabled);

	if (events.release != 0)
		sendTiltDirection(window, config, events.release, false);
	if (events.press != 0)
		sendTiltDirection(window, config, events.press, true);
}
