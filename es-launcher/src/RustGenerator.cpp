// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "RustGenerator.h"

#include "es-launcher/LaunchError.h"
#include "utils/RustText.h"

#include <algorithm>
#include <filesystem>
#include <list>
#include <string>
#include <vector>

namespace es::launcher
{
	namespace
	{
		using Utils::RustText::text;
		using Utils::RustText::view;

		// The launch as Rust reads it. The texts point to the context: only the lists are made here.
		class LaunchView
		{
		  public:
			explicit LaunchView(const LaunchContext& ctx)
			    : mGame(options(ctx.settings.game())), mSystem(options(ctx.settings.system())), mGlobal(options(ctx.settings.global()))
			{
				for (const Controller& pad : ctx.controllers)
					addPad(pad);
				for (const auto& [emulator, arguments] : ctx.installedEmulators)
					addInstalled(emulator, arguments);
				for (const std::filesystem::path& folder : ctx.paths.decorations)
					mDecorations.push_back(view(folder.native()));

				mLaunch = { view(ctx.emulator), view(ctx.core), view(ctx.game.system), view(ctx.game.rom.native()),
					{ mGame.data(), mGame.size() }, { mSystem.data(), mSystem.size() }, { mGlobal.data(), mGlobal.size() },
					{ mPads.data(), mPads.size() },
					view(ctx.paths.bios.native()), view(ctx.paths.saves.native()),
					view(ctx.paths.screenshots.native()), view(ctx.paths.cache.native()), view(ctx.paths.emulatorConfigs.native()),
					{ mDecorations.data(), mDecorations.size() },
					{ mInstalled.data(), mInstalled.size() }, ctx.screenWidth, ctx.screenHeight,
					ctx.architecture == Architecture::X86_64, ctx.architecture == Architecture::AArch64,
					ctx.saveState.slot.has_value(), ctx.saveState.slot.value_or(0), view(ctx.saveState.file.native()) };
			}

			const EsLaunch* get() const
			{
				return &mLaunch;
			}

		  private:
			static std::vector<EsLaunchOption> options(const Settings::Layer& layer)
			{
				std::vector<EsLaunchOption> result;
				for (const auto& [key, value] : layer)
					result.push_back({ view(key), view(value) });
				return result;
			}

			void addPad(const Controller& pad)
			{
				std::vector<EsPadInput>& inputs = mInputs.emplace_back();
				for (const auto& [name, input] : pad.inputs)
					inputs.push_back({ view(name), static_cast<int32_t>(input.type), input.id, input.value });
				mPads.push_back({ pad.player, pad.deviceIndex, view(pad.guid), view(pad.name), view(pad.devicePath), { inputs.data(), inputs.size() } });
			}

			void addInstalled(const std::string& emulator, const std::vector<std::string>& arguments)
			{
				std::vector<EsText>& texts = mArguments.emplace_back();
				for (const std::string& argument : arguments)
					texts.push_back(view(argument));
				mInstalled.push_back({ view(emulator), { texts.data(), texts.size() } });
			}

			std::vector<EsLaunchOption> mGame;
			std::vector<EsLaunchOption> mSystem;
			std::vector<EsLaunchOption> mGlobal;
			// lists: what they hold does not move when they grow
			std::list<std::vector<EsPadInput>> mInputs;
			std::list<std::vector<EsText>> mArguments;
			std::vector<EsLaunchPad> mPads;
			std::vector<EsText> mDecorations;
			std::vector<EsInstalledEmulator> mInstalled;
			EsLaunch mLaunch{};
		};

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
