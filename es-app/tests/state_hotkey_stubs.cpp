// Minimal Log symbols for the StateHotkey test.

#include "Log.h"

#include <sstream>

LogLevel Log::mReportingLevel = LogError;
bool Log::mEnabled = false;

Log::Log(LogLevel) {}
Log::~Log() = default;

std::ostringstream& Log::stream()
{
	static thread_local std::ostringstream stream;
	return stream;
}

void Log::init() {}
void Log::flush() {}
void Log::close() {}
