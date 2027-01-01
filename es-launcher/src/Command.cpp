// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "es-launcher/Command.h"

#include "es_rust_launcher_command.h"
#include "utils/RustText.h"

#include <vector>

namespace es::launcher
{
	namespace
	{
		using Utils::RustText::append;
		using Utils::RustText::view;
	}   // namespace

	std::string shellQuote(const std::string& word)
	{
		std::string quoted;
		es_launcher_shell_quote(view(word), &quoted, append);
		return quoted;
	}

	std::string Command::toShellLine() const
	{
		std::vector<EsText> arguments;
		arguments.reserve(argv.size());
		for (const std::string& argument : argv)
			arguments.push_back(view(argument));

		std::vector<std::vector<EsText>> beforeItems(before.size());
		std::vector<EsTexts> beforeSteps(before.size());
		for (size_t i = 0; i < before.size(); ++i)
		{
			beforeItems[i].reserve(before[i].size());
			for (const std::string& argument : before[i])
				beforeItems[i].push_back(view(argument));
			beforeSteps[i] = { beforeItems[i].data(), beforeItems[i].size() };
		}

		std::vector<EsLauncherVariable> environment;
		environment.reserve(env.size());
		for (const auto& [name, value] : env)
			environment.push_back({ view(name), view(value) });

		const std::string folder = workingDirectory.string();
		const EsLauncherCommand command{ { arguments.data(), arguments.size() }, beforeSteps.data(), beforeSteps.size(),
			environment.data(), environment.size(), view(folder) };

		std::string line;
		es_launcher_shell_line(&command, &line, append);
		return line;
	}
}   // namespace es::launcher
