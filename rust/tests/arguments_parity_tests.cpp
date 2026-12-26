// Compares the command line read in Rust with the C++ code it replaced, see reference/OldArguments.h.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/OldArguments.h"
#include "utils/RustText.h"

#include <cstdio>
#include <iterator>
#include <random>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	void apply(void* out, const EsArgument* argument)
	{
		Old::Changes& changes = *static_cast<Old::Changes*>(out);
		const std::string number = std::to_string(argument->number);
		const std::string text = Utils::RustText::text(argument->text);
		switch (argument->target)
		{
		case EsArgumentTarget::Bool:
		case EsArgumentTarget::Int:
			changes[Utils::RustText::text(argument->name)] = number;
			break;
		case EsArgumentTarget::Text:
			changes[Utils::RustText::text(argument->name)] = text;
			break;
		case EsArgumentTarget::Video:
			changes["video"] = text;
			break;
		case EsArgumentTarget::VideoDuration:
			changes["duration"] = number;
			break;
		case EsArgumentTarget::DemoFolder:
			changes["folder"] = text;
			[[fallthrough]];
		case EsArgumentTarget::Demo:
			changes["demo"] = "1";
			break;
		case EsArgumentTarget::ShowHiddenFiles:
			changes["hidden files"] = "1";
			break;
		case EsArgumentTarget::NoStartupGame:
			changes["startup game"] = "0";
			break;
		}
	}

	bool readOld(const std::vector<std::string>& arguments, Old::Changes& changes)
	{
		std::vector<const char*> argv = { "emulationstation" };
		for (const auto& argument : arguments)
			argv.push_back(argument.c_str());
		const int argc = static_cast<int>(argv.size());

		Old::Settings::getInstance()->changes.clear();
		Old::gPlayVideo = "";
		Old::gRenderDemoCapture = "";
		Old::gPlayVideoDuration = 0;
		Old::gRenderDemo = false;
		Old::enable_startup_game = true;
		const bool runs = Old::parseDisplayArgs(argc, argv.data()) && Old::parseSystemArgs(argc, argv.data());

		changes = Old::Settings::getInstance()->changes;
		if (!Old::gPlayVideo.empty())
			changes["video"] = Old::gPlayVideo;
		if (Old::gPlayVideoDuration != 0)
			changes["duration"] = std::to_string(Old::gPlayVideoDuration);
		if (!Old::gRenderDemoCapture.empty())
			changes["folder"] = Old::gRenderDemoCapture;
		if (Old::gRenderDemo)
			changes["demo"] = "1";
		if (!Old::enable_startup_game)
			changes["startup game"] = "0";
		return runs;
	}

	// What an option takes: it is always there for those that crashed without it
	struct Option
	{
		const char* name;
		size_t values;
		bool canMiss;
	};

	const Option options[] = { { "--video", 1, false }, { "--videoduration", 1, false }, { "--vsync", 1, false }, { "--max-vram", 1, false },
		{ "--monitor", 1, true }, { "--resolution", 2, true }, { "--screensize", 2, true }, { "--screenoffset", 2, true }, { "--screenrotate", 1, true },
		{ "--splash-image", 1, true }, { "--anti-aliasing", 1, true }, { "--render-demo-capture", 1, true }, { "--render-demo", 0, true },
		{ "--fullscreen-borderless", 0, true }, { "--fullscreen", 0, true }, { "--windowed", 0, true }, { "--gamelist-only", 0, true },
		{ "--ignore-gamelist", 0, true }, { "--show-hidden-files", 0, true }, { "--draw-framerate", 0, true }, { "--no-exit", 0, true },
		{ "--exit-on-reboot-required", 0, true }, { "--no-startup-game", 0, true }, { "--no-splash", 0, true }, { "--debug", 0, true },
		{ "--force-kiosk", 0, true }, { "--force-kid", 0, true }, { "--force-disable-filters", 0, true }, { "--help", 0, true }, { "-h", 0, true },
		{ "--unknown", 0, true }, { "game.zip", 0, true }, { "--home", 1, true } };
	const char* const values[] = { "0", "1", "2", "4", "on", "off", "1280", "-90", " 7", "+3", "12px", "/a b/c.mp4", "px" };

	std::vector<std::string> randomArguments()
	{
		std::vector<std::string> arguments;
		for (size_t i = below(7); i > 0; --i)
		{
			// The help stops everything: not too often
			size_t option = below(std::size(options));
			if (std::string(options[option].name).find("-h") == 0 || std::string(options[option].name) == "--help")
				option = below(std::size(options));

			arguments.emplace_back(options[option].name);
			for (size_t value = 0; value < options[option].values; ++value)
				if (!(options[option].canMiss && i == 1 && below(4) == 0))
					arguments.emplace_back(values[below(std::size(values))]);
		}
		return arguments;
	}
}   // namespace

int main()
{
	size_t runs = 0;
	for (int i = 0; i < 1000000; ++i)
	{
		const std::vector<std::string> arguments = randomArguments();
		std::vector<EsText> texts;
		for (const auto& argument : arguments)
			texts.push_back(Utils::RustText::view(argument));

		Old::Changes now;
		std::string error;
		const EsArgumentsOutcome outcome = es_arguments_read({ texts.data(), texts.size() }, &now, apply, &error, Utils::RustText::append);

		// The options that change nothing
		if (now["duration"] == "0")
			now["duration"] = "";
		std::erase_if(now, [](const auto& change)
		    { return change.second.empty(); });

		Old::Changes before;
		const bool ran = readOld(arguments, before);
		const bool isSame = ran ? outcome == EsArgumentsOutcome::Run && error.empty() && now == before : outcome != EsArgumentsOutcome::Run && error.empty() == (outcome == EsArgumentsOutcome::Help);
		runs += ran ? 1 : 0;
		if (!isSame && ++failures <= 10)
		{
			printf("FAILED");
			for (const auto& argument : arguments)
				printf(" %s", argument.c_str());
			printf("\n");
		}
	}

	if (failures == 0)
		printf("OK: the same as the C++ code, ES starts %zu times\n", runs);
	return failures == 0 ? 0 : 1;
}
