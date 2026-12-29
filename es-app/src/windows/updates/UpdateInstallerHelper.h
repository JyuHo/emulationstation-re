#pragma once

#include <string>

// Starts a detached PowerShell helper that waits for ES to close, runs the Windows installer of the update in the
// folder of ES, then starts ES again. The files of the helper are kept in `folder` (the cache of updates).
bool startUpdateInstaller(const std::string& appDir, const std::string& setup, const std::string& exe, const std::string& folder, std::string& error);
