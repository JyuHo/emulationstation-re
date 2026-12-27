// TODO: the volume of Windows. Until then, the volume menus are not shown.
#include "VolumeControl.h"

std::weak_ptr<VolumeControl> VolumeControl::sInstance;

VolumeControl::VolumeControl()
    : internalVolume(100)
{
}

VolumeControl::~VolumeControl() = default;

std::shared_ptr<VolumeControl>& VolumeControl::getInstance()
{
	static std::shared_ptr<VolumeControl> instance(new VolumeControl);
	return instance;
}

void VolumeControl::init() {}

void VolumeControl::deinit() {}

int VolumeControl::getVolume() const
{
	return internalVolume;
}

void VolumeControl::setVolume(int volume)
{
	internalVolume = volume;
}

bool VolumeControl::isAvailable()
{
	return false;
}
