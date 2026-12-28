// The volume of Windows: see VolumeControlEndpoint.cpp
#include "VolumeControl.h"

std::weak_ptr<VolumeControl> VolumeControl::sInstance;

VolumeControl::VolumeControl()
    : internalVolume(0)
{
	init();
}

VolumeControl::~VolumeControl()
{
	deinit();
}

std::shared_ptr<VolumeControl>& VolumeControl::getInstance()
{
	static std::shared_ptr<VolumeControl> instance(new VolumeControl);
	return instance;
}
