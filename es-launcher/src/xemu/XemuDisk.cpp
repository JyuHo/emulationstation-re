// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "xemu/XemuDisk.h"

namespace es::launcher::xemu
{
	namespace fs = std::filesystem;

	bool copyHardDisk(const fs::path& blank, const fs::path& disk, std::error_code& ec)
	{
		// a link to a drive that is not there stays as it is
		if (fs::exists(fs::symlink_status(disk, ec)))
		{
			ec = std::make_error_code(std::errc::file_exists);
			return false;
		}

		fs::path part = disk;
		part += ".tmp";
		fs::remove(part, ec);   // left by a copy that was interrupted
		if (fs::copy_file(blank, part, ec))
			fs::rename(part, disk, ec);
		if (!ec)
			return true;

		std::error_code ignored;
		fs::remove(part, ignored);
		return false;
	}
}   // namespace es::launcher::xemu
