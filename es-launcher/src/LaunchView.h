// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#pragma once

#include "es-launcher/LaunchContext.h"
#include "es_rust.h"

#include <filesystem>
#include <list>
#include <string>
#include <vector>

namespace es::launcher
{
	// The launch as Rust reads it. The texts point to the context, that must live longer: only the lists and the paths are made here.
	class LaunchView
	{
	  public:
		explicit LaunchView(const LaunchContext& ctx);
		LaunchView(const LaunchView&) = delete;
		LaunchView& operator=(const LaunchView&) = delete;

		const EsLaunch* get() const
		{
			return &mLaunch;
		}

	  private:
		EsText text(const std::filesystem::path& path);
		EsLaunchOptions options(const Settings::Layer& layer);
		EsLockedGame locked(const LaunchContext& ctx);
		EsTexts folders(const std::vector<std::filesystem::path>& paths);
		EsPadInputs inputs(const Controller& pad);
		void addPad(const Controller& pad, bool hasUdev);
		void addInstalled(const std::string& emulator, const std::vector<std::string>& arguments);

		// lists: what they hold does not move when they grow
		std::list<std::string> mPaths;
		std::list<std::vector<EsLaunchOption>> mOptions;
		std::list<std::vector<EsPadInput>> mInputs;
		std::list<std::vector<EsText>> mTexts;
		std::list<Controller> mUdevPads;
		std::vector<EsLaunchPad> mPads;
		std::vector<EsInstalledEmulator> mInstalled;
		EsLaunch mLaunch{};
	};
}   // namespace es::launcher
