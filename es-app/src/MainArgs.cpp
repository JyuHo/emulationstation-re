// Command line of EmulationStation: --home is read first because it decides where the settings
// live, then the options fill the settings before the window is created. What each option does is
// in Rust, see es_rust_arguments.h. An invalid value makes the startup fail; an unknown argument
// is ignored.
#include "MainInternal.h"

#include "Paths.h"
#include "PathsSystem.h"
#include "Settings.h"
#include "es_rust_arguments.h"
#include "utils/RustText.h"

#include <iostream>
#include <vector>

static void applyArgument(void*, const EsArgument* argument)
{
	const std::string name = Utils::RustText::text(argument->name);
	const std::string text = Utils::RustText::text(argument->text);
	switch (argument->target)
	{
	case EsArgumentTarget::Bool:
		Settings::getInstance()->setBool(name, argument->number != 0);
		break;
	case EsArgumentTarget::Int:
		Settings::getInstance()->setInt(name, argument->number);
		break;
	case EsArgumentTarget::Text:
		Settings::getInstance()->setString(name, text);
		break;
	case EsArgumentTarget::Video:
		gPlayVideo = text;
		break;
	case EsArgumentTarget::VideoDuration:
		gPlayVideoDuration = argument->number;
		break;
	case EsArgumentTarget::DemoFolder:
		gRenderDemoCapture = text;
		[[fallthrough]];
	case EsArgumentTarget::Demo:
		gRenderDemo = true;
		break;
	case EsArgumentTarget::ShowHiddenFiles:
		Settings::setShowHiddenFiles(true);
		break;
	case EsArgumentTarget::NoStartupGame:
		enable_startup_game = false;
		break;
	}
}

// The executable path is recorded first: the configuration needs it. A failure stops the startup
// before any window or settings file is created.
bool parseArgs(int argc, char* argv[])
{
	Paths::setExePath(PathsSystem::program(argv[0]));

	std::vector<EsText> arguments;
	for (int i = 1; i < argc; i++)
		arguments.push_back(Utils::RustText::view(argv[i]));
	const EsTexts texts = { arguments.data(), arguments.size() };

	// --home must be read before any Settings::getInstance(): the settings live under that path
	const std::string home = Utils::RustText::text(es_arguments_home(texts));
	if (!home.empty())
		Paths::setHomePath(home);

	std::string error;
	const EsArgumentsOutcome outcome = es_arguments_read(texts, nullptr, applyArgument, &error, Utils::RustText::append);
	if (outcome == EsArgumentsOutcome::Help)
		printHelp();

	std::cerr << error;
	return outcome == EsArgumentsOutcome::Run;
}
