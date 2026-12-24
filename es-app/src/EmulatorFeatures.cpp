#include "CustomFeatures.h"

EmulatorFeatures::Features operator|(EmulatorFeatures::Features a, EmulatorFeatures::Features b)
{
	return static_cast<EmulatorFeatures::Features>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}

EmulatorFeatures::Features operator&(EmulatorFeatures::Features a, EmulatorFeatures::Features b)
{
	return static_cast<EmulatorFeatures::Features>(static_cast<unsigned>(a) & static_cast<unsigned>(b));
}
