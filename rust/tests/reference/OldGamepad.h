// The controls of the pads in C++, used by the parity tests only.
#pragma once

#include "util/Gamepad.h"

namespace es::launcher::util::reference
{
	std::optional<PadControl> padControl(std::string_view esInput);
	PadControl hotkeyControl(const Controller& pad);
	std::string gameControllerConfig(const std::vector<Controller>& controllers);
	std::string guidWithoutCrc(std::string_view guid);
	void setPadEnvironment(Command& cmd, const std::vector<Controller>& controllers);
}   // namespace es::launcher::util::reference
