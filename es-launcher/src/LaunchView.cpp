// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "LaunchView.h"

#include "es-launcher/EvdevLayout.h"
#include "es_rust.h"
#include "es_rust_pad_layout.h"
#include "utils/RustText.h"

#include <optional>

namespace es::launcher
{
	using Utils::RustText::view;

	static EsNetplay netplay(const LaunchContext& ctx)
	{
		if (!ctx.netplay)
			return { -1, 0, {}, {}, {}, {}, 0 };
		const Netplay& game = *ctx.netplay;
		return { static_cast<int32_t>(game.mode), game.port, view(game.host), view(game.password), view(game.session),
			view(game.nickname), game.ping };
	}

	LaunchView::LaunchView(const LaunchContext& ctx)
	{
		// only RetroArch needs the numbers of udev
		const bool hasUdev = es_pad_uses_udev(view(ctx.emulator));
		for (const Controller& pad : ctx.controllers)
			addPad(pad, hasUdev);
		for (const auto& [emulator, arguments] : ctx.installedEmulators)
			addInstalled(emulator, arguments);

		const LaunchPaths& paths = ctx.paths;
		const SaveState& state = ctx.saveState;
		mLaunch = { view(ctx.emulator), view(ctx.core), view(ctx.game.system), text(ctx.game.rom),
			options(ctx.settings.game()), options(ctx.settings.system()), options(ctx.settings.global()),
			{ mPads.data(), mPads.size() },
			text(paths.bios), text(paths.saves), text(paths.screenshots),
			text(paths.cache), text(paths.emulatorConfigs), folders(paths.decorations),
			{ mInstalled.data(), mInstalled.size() }, ctx.screenWidth, ctx.screenHeight,
			ctx.architecture == Architecture::X86_64, ctx.architecture == Architecture::AArch64,
			state.slot.has_value(), state.slot.value_or(0), text(state.file),
			state.autoSave, ctx.currentSlot.has_value(), ctx.currentSlot.value_or(0),
			text(paths.cores), folders(paths.videoFilters), folders(paths.shaders), netplay(ctx), locked(ctx) };
	}

	// Windows keeps its paths in UTF-16
	EsText LaunchView::text(const std::filesystem::path& path)
	{
		return view(mPaths.emplace_back(path.string()));
	}

	EsLaunchOptions LaunchView::options(const Settings::Layer& layer)
	{
		std::vector<EsLaunchOption>& options = mOptions.emplace_back();
		for (const auto& [key, value] : layer)
			options.push_back({ view(key), view(value) });
		return { options.data(), options.size() };
	}

	EsLockedGame LaunchView::locked(const LaunchContext& ctx)
	{
		if (!ctx.challenge)
			return {};
		const Challenge& challenge = *ctx.challenge;
		return { true, challenge.commandPort, options(challenge.coreOptions), view(challenge.folder) };
	}

	EsTexts LaunchView::folders(const std::vector<std::filesystem::path>& paths)
	{
		std::vector<EsText>& texts = mTexts.emplace_back();
		for (const std::filesystem::path& path : paths)
			texts.push_back(text(path));
		return { texts.data(), texts.size() };
	}

	EsPadInputs LaunchView::inputs(const Controller& pad)
	{
		std::vector<EsPadInput>& inputs = mInputs.emplace_back();
		for (const auto& [name, input] : pad.inputs)
			inputs.push_back({ view(name), static_cast<int32_t>(input.type), input.id, input.value });
		return { inputs.data(), inputs.size() };
	}

	void LaunchView::addPad(const Controller& pad, bool hasUdev)
	{
		const auto layout = hasUdev ? EvdevLayout::read(pad.devicePath) : std::nullopt;
		const EsPadInputs udev = layout ? inputs(mUdevPads.emplace_back(layout->sdlToUdev(pad))) : EsPadInputs{};
		mPads.push_back({ pad.player, pad.deviceIndex, view(pad.guid), view(pad.name), view(pad.devicePath), inputs(pad), layout.has_value(), udev, view(pad.mapping) });
	}

	void LaunchView::addInstalled(const std::string& emulator, const std::vector<std::string>& arguments)
	{
		std::vector<EsText>& texts = mTexts.emplace_back();
		for (const std::string& argument : arguments)
			texts.push_back(view(argument));
		mInstalled.push_back({ view(emulator), { texts.data(), texts.size() } });
	}
}   // namespace es::launcher
