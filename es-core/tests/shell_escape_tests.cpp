// Unit tests for the shell escaping of launch command values. Built with -DES_TESTS=ON, run with ctest.
// Each value goes through a real /bin/sh: it must come back as one word, unchanged, and run nothing.

#include "utils/StringUtil.h"

#include <cstdio>
#include <string>
#include <unistd.h>

static int failures = 0;

// What `sh -c "printf '<%s>' <word>"` prints: one <...> per word the shell made of it
static std::string throughShell(const std::string& word)
{
	const std::string cmd = "printf '<%s>' " + word;
	FILE* pipe = popen(cmd.c_str(), "r");
	if (pipe == nullptr)
		return "popen failed";

	std::string out;
	char buf[256];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), pipe)) > 0)
		out.append(buf, n);
	pclose(pipe);
	return out;
}

static void expectRoundTrip(const std::string& value, const char* what)
{
	const std::string want = "<" + value + ">";
	const std::string escaped = throughShell(Utils::String::shellEscape(value));
	if (escaped != want)
	{
		std::fprintf(stderr, "FAIL shellEscape %s: got %s, expected %s\n", what, escaped.c_str(), want.c_str());
		++failures;
	}
	const std::string quoted = throughShell(Utils::String::shellQuote(value));
	if (quoted != want)
	{
		std::fprintf(stderr, "FAIL shellQuote %s: got %s, expected %s\n", what, quoted.c_str(), want.c_str());
		++failures;
	}
}

static void expectEqual(const std::string& actual, const std::string& expected, const char* what)
{
	if (actual != expected)
	{
		std::fprintf(stderr, "FAIL %s: got %s, expected %s\n", what, actual.c_str(), expected.c_str());
		++failures;
	}
}

int main()
{
	// A path without special characters is left as it is, so logged commands stay readable
	expectEqual(Utils::String::shellEscape("/home/user/roms/snes/Zelda.sfc"), "/home/user/roms/snes/Zelda.sfc", "plain path");
	expectEqual(Utils::String::shellEscape("Super Mario (USA).sfc"), "Super\\ Mario\\ \\(USA\\).sfc", "spaces and parentheses");

	expectRoundTrip("Super Mario World (USA) [!].sfc", "brackets");
	expectRoundTrip("Tom & Jerry's \"Big\" Day.zip", "quotes and ampersand");
	expectRoundTrip("a;b|c<d>e", "separators and redirections");
	expectRoundTrip("$HOME ${HOME} $(id) `id`", "expansions and substitutions");
	expectRoundTrip("~user #comment", "tilde and hash");
	expectRoundTrip("back\\slash\\;", "backslashes");
	expectRoundTrip("tab\there", "tab");
	expectRoundTrip("new\nline", "newline");
	expectRoundTrip("*?[a]", "globs");
	expectRoundTrip("Pokémon ★ ポケモン", "UTF-8");
	expectRoundTrip("", "empty");

	// Nothing an escaped value holds is run: a marker file it tries to create must not appear
	char dir[] = "/tmp/es-shell-escape-XXXXXX";
	if (mkdtemp(dir) != nullptr)
	{
		const std::string marker = std::string(dir) + "/ran";
		const std::string attack = "x`touch " + marker + "`$(touch " + marker + ");touch " + marker;
		throughShell(Utils::String::shellEscape(attack));
		throughShell(Utils::String::shellQuote(attack));
		if (access(marker.c_str(), F_OK) == 0)
		{
			std::fprintf(stderr, "FAIL an escaped value ran a command\n");
			++failures;
			unlink(marker.c_str());
		}
		rmdir(dir);
	}

	if (failures == 0)
		std::printf("shell escape tests passed\n");
	return failures == 0 ? 0 : 1;
}
