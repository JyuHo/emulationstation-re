// TODO: the picture of the screen, with the control center of Windows
#include "ControlCenterInternal.h"

namespace ControlCenterDetail
{
	void setX11Mapped(SDL_Window*, bool) {}

	bool captureScreen(const std::string&)
	{
		return false;
	}
}   // namespace ControlCenterDetail
