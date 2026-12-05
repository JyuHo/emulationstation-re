// Minimal symbols for the ImageIO test, so it does not link the whole renderer.

#include "Log.h"
#include "math/Misc.h"
#include "renderers/Renderer.h"

#include <cmath>
#include <sstream>

LogLevel Log::mReportingLevel = LogError;
bool Log::mEnabled = false;

Log::Log(LogLevel)
{
}

Log::~Log() = default;

std::ostringstream& Log::stream()
{
	static thread_local std::ostringstream stream;
	return stream;
}

void Log::init() {}
void Log::flush() {}
void Log::close() {}

namespace Math
{
	float round(const float value)
	{
		return static_cast<float>(std::lround(value));
	}
}   // namespace Math

namespace Renderer
{
	int getScreenWidth()
	{
		return 0;
	}
	int getScreenHeight()
	{
		return 0;
	}
}   // namespace Renderer
