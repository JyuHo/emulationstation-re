// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "RustGenerator.h"

#include "LaunchView.h"
#include "es-launcher/LaunchError.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <string>
#include <vector>

namespace es::launcher
{
	namespace
	{
		using Utils::RustText::text;

		struct Answer
		{
			Command command;
			std::string error;
		};

		void addPart(void* out, EsLaunchPart part, EsText name, EsText value) noexcept
		{
			Answer& answer = *static_cast<Answer*>(out);
			switch (part)
			{
			case ES_LAUNCH_ARGUMENT:
				answer.command.argv.push_back(text(name));
				break;
			case ES_LAUNCH_BEFORE:
				answer.command.before.push_back({ text(name) });
				break;
			case ES_LAUNCH_BEFORE_ARGUMENT:
				answer.command.before.back().push_back(text(name));
				break;
			case ES_LAUNCH_VARIABLE:
				answer.command.env[text(name)] = text(value);
				break;
			case ES_LAUNCH_FOLDER:
				answer.command.workingDirectory = text(name);
				break;
			case ES_LAUNCH_OVERLAY:
				answer.command.bezelOverlay = text(name);
				break;
			case ES_LAUNCH_CLOSED_BY_HOTKEY:
				answer.command.closeOnHotkey = true;
				break;
			case ES_LAUNCH_ERROR:
				answer.error = text(name);
				break;
			}
		}

		bool registerAll()
		{
			std::vector<std::string> emulators;
			es_launch_emulators(&emulators, Utils::RustText::addItem);
			return std::ranges::all_of(emulators, [](const std::string& emulator)
			    { return Registry::instance().add(emulator, []
				      { return std::make_unique<RustGenerator>(); }); });
		}

		const bool registered = registerAll();   // NOLINT(bugprone-throwing-static-initialization): as every generator
	}   // namespace

	Command RustGenerator::configure(const LaunchContext& ctx)
	{
		const LaunchView launch(ctx);
		Answer answer;
		if (const int32_t code = es_launch(launch.get(), &answer, addPart))
			throw LaunchError(static_cast<ErrorCode>(code), answer.error);
		return answer.command;
	}

	void RustGenerator::cleanup(const LaunchContext& ctx)
	{
		es_launch_finish(LaunchView(ctx).get());
	}
}   // namespace es::launcher
