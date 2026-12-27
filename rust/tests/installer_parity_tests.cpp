// Compares the texts of the pages that install something with the C++ code they replaced: GuiEmulatorCatalogList.cpp,
// GuiBatoceraThemeEntry.cpp and GuiBezelInstaller.cpp. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_installer.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using Utils::RustText::view;

namespace
{
	int failures = 0;
	std::mt19937 generator(20261228);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	void check(const std::string& expected, const std::string& found, const char* what)
	{
		if (expected != found && ++failures <= 10)
			printf("FAILED %s: \"%s\" instead of \"%s\"\n", what, found.c_str(), expected.c_str());
	}

	// a translated text, without the files of the languages
	std::string translated(const std::string& text)
	{
		return "<" + text + ">";
	}

	void say(void* text, EsRowLabel piece)
	{
		const std::string words = Utils::RustText::text(piece.text);
		static_cast<std::string*>(text)->append(piece.isTranslated ? translated(words) : words);
	}

	std::string word()
	{
		static const std::vector<std::string> words = { "", "", "a", "1.2", "es-theme-Mono", "MONO", "mono", "é\r\nb", "snes, nes", "%s" };
		return words[below(words.size())];
	}

	std::string oldBuildText(EsInstallBuildKind kind, const std::string& version, const std::string& size)
	{
		if (kind == EsInstallBuildKind::None)
			return translated("Requires Flatpak");
		if (kind == EsInstallBuildKind::Flatpak)
			return "Flatpak  " + version;

		std::string text = (kind == EsInstallBuildKind::AppImage ? "AppImage" : translated("Archive")) + "  " + version;
		if (!size.empty())
			text += "  \uf019  " + size;
		return text;
	}

	std::string oldStateText(EsInstallState state)
	{
		switch (state)
		{
		case EsInstallState::Installed:
			return translated("INSTALLED");
		case EsInstallState::UpdateAvailable:
			return translated("UPDATE AVAILABLE");
		case EsInstallState::System:
			return translated("INSTALLED BY THE SYSTEM");
		default:
			return translated("NOT INSTALLED");
		}
	}

	void compareProgram()
	{
		const auto kind = static_cast<EsInstallBuildKind>(below(4));
		const auto state = static_cast<EsInstallState>(below(4));
		const std::string version = word(), size = word(), description = word(), systems = word();
		const bool isPending = below(4) == 0, isCore = below(2) == 0;

		const EsInstallBuild build = { kind, view(version), view(size) };
		std::string text;
		es_build_text(&build, &text, say);
		check(oldBuildText(kind, version, size), text, "build");

		std::string expected = translated("CURRENTLY IN DOWNLOAD QUEUE");
		if (!isPending)
		{
			expected = oldStateText(state);
			if (isCore)
				expected += "  \uf073  " + version;
			else
				expected += (description.empty() ? "" : "  " + description) + "\r\n" + oldBuildText(kind, version, size);
			if (!systems.empty())
				expected += "\r\n\uf11b  " + systems;
		}

		const EsInstallProgram program = { state, isPending, view(isCore ? "" : description), isCore ? nullptr : &build, view(version), view(systems) };
		text.clear();
		es_program_details(&program, &text, say);
		check(expected, text, "program");
	}

	void compareTheme()
	{
		const std::string author = word(), date = word(), address = "https://a.b/" + word();
		const int size = static_cast<int>(below(3)) * 7, stars = static_cast<int>(below(7)) - 1;
		const bool isCurrent = below(3) == 0, isPending = below(3) == 0;

		std::string expected = "\uf007  " + author;
		if (size > 0)
			expected += "  \uf019  " + std::to_string(size) + "Mb";
		if (!date.empty())
		{
			expected += "\r\n\uf073  " + date + "  ";
			for (int i = 0; i < stars; i++)
				expected += "\uf006 ";
		}
		expected += "\r\n\uf0AC  " + address;
		if (isCurrent)
			expected = "\uf05A  " + translated("CURRENT THEME") + "  " + expected;
		else if (isPending)
			expected = translated("CURRENTLY IN DOWNLOAD QUEUE");

		const EsInstallTheme theme = { view(author), view(date), view(address), size, stars, isCurrent, isPending };
		std::string text;
		es_theme_details(&theme, &text, say);
		check(expected, text, "theme");
	}

	std::string lower(std::string text)
	{
		std::transform(text.begin(), text.end(), text.begin(), [](char letter)
		    { return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter + 32) : letter; });
		return text;
	}

	void compareCurrent()
	{
		const std::string setting = word(), name = word(), folder = word();
		const bool isCurrent = lower(setting) == lower(folder) || lower(setting) == lower(name);
		const bool found = es_is_current_theme(view(setting), view(name), view("https://a.b/" + folder));
		check(isCurrent ? "yes" : "no", found ? "yes" : "no", "current theme");
	}

	void compareBezels()
	{
		static const std::vector<std::string> sets = { "", "auto", "AUTO", "Auto", "thebezelproject", "mine" };
		const std::string current = sets[below(sets.size())];
		const bool isInstalled = below(2) == 0;

		std::string expected = current;
		if (isInstalled && (current.empty() || current == "AUTO" || current == "auto"))
			expected = "thebezelproject";
		if (!isInstalled && current == "thebezelproject")
			expected = "";

		std::string set;
		const bool isNew = es_bezels_after(view(current), isInstalled, &set, Utils::RustText::append);
		check(expected, isNew ? set : current, "bezels");
	}
}   // namespace

int main()
{
	for (int round = 0; round < 50000; ++round)
	{
		compareProgram();
		compareTheme();
		compareCurrent();
		compareBezels();
	}

	printf(failures == 0 ? "OK\n" : "%d differences\n", failures);
	return failures == 0 ? 0 : 1;
}
