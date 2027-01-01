// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

// The C++ code of es-launcher/src/Command.cpp before the port to Rust.

#pragma once
#ifndef ES_REFERENCE_OLD_LAUNCHER_COMMAND_H
#define ES_REFERENCE_OLD_LAUNCHER_COMMAND_H

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace es::launcher::reference::launcher_command
{
	inline std::string shellQuote(const std::string& word)
	{
		std::string quoted = "'";
		for (char c : word)
		{
			if (c == '\'')
				quoted += "'\\''";
			else
				quoted += c;
		}
		quoted += "'";
		return quoted;
	}

	inline std::string words(const std::map<std::string, std::string>& env, const std::vector<std::string>& argv)
	{
		std::string line;
		for (const auto& [name, value] : env)
			line += name + "=" + shellQuote(value) + " ";

		for (size_t i = 0; i < argv.size(); ++i)
		{
			if (i > 0)
				line += ' ';
			line += shellQuote(argv[i]);
		}
		return line;
	}

	struct Command
	{
		std::vector<std::string> argv;
		std::map<std::string, std::string> env;
		std::vector<std::vector<std::string>> before;
		std::filesystem::path workingDirectory;

		std::string toShellLine() const
		{
			std::string line;
			for (const auto& step : before)
				line += words(env, step) + " ; ";
			line += words(env, argv);

			if (!before.empty())   // one command for the redirections ES adds after it
				line = "{ " + line + " ; }";

			if (!workingDirectory.empty())
				line = "cd " + shellQuote(workingDirectory.string()) + " && " + line;

			return line;
		}
	};
}   // namespace es::launcher::reference::launcher_command

#endif   // ES_REFERENCE_OLD_LAUNCHER_COMMAND_H
