// Asks the same desktop for its volume and for a picture of the screen with the Rust code and with the C++ code that it
// replaced (reference/OldControlCenter.h), then compares what the tools were asked. The tools are scripts made for the
// test: nothing of the real desktop is used. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_control_center.h"
#include "reference/OldControlCenter.h"
#include "utils/RustText.h"

#include <fstream>
#include <iterator>
#include <random>

namespace
{
	using OldControlCenter::AudioBackend;
	using Utils::RustText::view;

	std::mt19937_64 generator(20261235);   // always the same data, so a failure can be reproduced
	size_t failures = 0;
	std::string folder;

	size_t below(size_t count)
	{
		return generator() % count;
	}

	std::string pick(const std::vector<std::string>& from)
	{
		return from[below(from.size())];
	}

	void check(bool isSame, const char* what, const std::string& of)
	{
		if (!isSame && ++failures <= 10)
			printf("%s: %s\n", what, of.c_str());
	}

	void writeTool(const std::string& name, const std::string& script)
	{
		const std::string file = folder + "/bin/" + name;
		std::ofstream(file) << "#!/bin/sh\necho \"" << name << "|$*\" >> '" << folder << "/asked'\n"
		                    << script << "\n";
		std::filesystem::permissions(file, std::filesystem::perms::owner_all);
	}

	// What the tools were asked since the last time
	std::string asked()
	{
		std::ifstream file(folder + "/asked");
		const std::string lines{ std::istreambuf_iterator<char>(file), {} };
		std::filesystem::remove(folder + "/asked");
		return lines;
	}

	void newDesktop()
	{
		std::filesystem::remove_all(folder + "/bin");
		std::filesystem::create_directories(folder + "/bin");
	}

	void compareSound()
	{
		newDesktop();
		const std::string end = pick({ "", "exit 1" });
		std::string all;
		for (const char* tool : { "wpctl", "pactl", "amixer" })
			if (below(3) != 0)
			{
				const std::string answer = pick({ "Volume: 0.45", "Volume: 1.00 [MUTED]", "Volume: 0.005", "Volume:", "Volume: x", "Volume: front-left: 42598 /  65% / -11,23 dB",
				    "Front Left: 48497 [74%] [on]", "%", "a % 12%", "150%", "no answer", "" });
				writeTool(tool, "echo '" + answer + "'\necho 'Volume: 0.99 99%' >&2\n" + end);
				all += std::string(tool) + "=" + answer + " ";
			}

		const AudioBackend backend = OldControlCenter::detectAudioBackend();
		const std::string oldSearch = asked();
		const EsMixer mixer = es_mixer_find();
		check(static_cast<int>(mixer) == static_cast<int>(backend) && asked() == oldSearch, "mixer", all);

		check(OldControlCenter::systemVolume(backend) == es_mixer_volume(mixer), "volume", all);
		asked();

		const int volume = static_cast<int>(below(140)) - 20;
		OldControlCenter::setSystemVolume(backend, volume);
		const std::string oldChange = asked();
		es_mixer_set_volume(mixer, volume);
		check(asked() == oldChange, "new volume", all + std::to_string(volume));
	}

	void comparePicture()
	{
		newDesktop();
		// The last word of all these commands is the file
		std::string all;
		for (const char* tool : { "grim", "spectacle", "ffmpeg", "import", "scrot" })
			if (below(3) != 0)
			{
				const bool works = below(3) == 0;
				writeTool(tool, works ? "for file; do :; done; echo x > \"$file\"" : "exit 2");
				all += std::string(tool) + (works ? "+ " : "- ");
			}

		const std::string display = pick({ "", ":0", "host:1.0" });
		if (display.empty())
			unsetenv("DISPLAY");
		else
			setenv("DISPLAY", display.c_str(), 1);
		const bool isWayland = below(2) == 0;
		const std::string picture = folder + "/a picture.png";

		const bool isOldThere = OldControlCenter::captureScreen(picture, isWayland);
		const std::string oldTools = asked();
		check(isOldThere == es_screenshot(view(picture), isWayland, view(display), 1920, 1080), "picture", all);
		check(asked() == oldTools, "tools", all);
		check(isOldThere == std::filesystem::exists(picture), "file", all);
		std::filesystem::remove(picture);
	}
}   // namespace

int main()
{
	folder = (std::filesystem::temp_directory_path() / ("es-control-center-" + std::to_string(getpid()))).string();
	std::filesystem::create_directories(folder);
	setenv("PATH", (folder + "/bin").c_str(), 1);

	for (int i = 0; i < 150; i++)
	{
		compareSound();
		comparePicture();
	}

	std::filesystem::remove_all(folder);
	printf("150 desktops, %zu different\n", failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
