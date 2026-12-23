#pragma once

#include <filesystem>
#include <string>

namespace es::launcher::util
{
	class IniFile;
}

namespace es::launcher::reference
{
	// Applies Profiles/GCPad or Profiles/Wiimote/*.ini when one names this pad.
	// A profile saved for another pad of the same name has its device references
	// rewritten to `device` (SDL/<n>/<name>).
	bool applyPadProfile(util::IniFile& ini, const std::string& section, const std::string& padName,
	    const std::filesystem::path& directory, const std::string& device);
}   // namespace es::launcher::reference
