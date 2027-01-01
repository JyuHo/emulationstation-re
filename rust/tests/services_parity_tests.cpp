// Compares what ES understands of the commands of the system, and the access to the files by the web API, with the C++
// code they replaced (reference/), on made-up answers. Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldServices.h"
#include "services/HttpFileAccess.h"
#include "system/SystemServicesInternal.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace OldHttpFileAccess
{
	bool resolvePath(const std::string& rootPath, const std::string& relativePath, std::string& resolved, bool mustExist);
	HttpFileAccess::Access check(const std::string& remoteAddr, const std::string& hostHeader, const std::string& authorizationHeader, const std::string& password);
}   // namespace OldHttpFileAccess

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261224);   // always the same data, so a failure can be reproduced
	std::string answer;   // of the next commands
	std::map<std::string, std::string> answers;   // by last argument, before `answer`
	int exitCode = 0;

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	std::string joined(size_t most, std::initializer_list<const char*> list)
	{
		std::string result;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			result += pick(list);
		return result;
	}

	size_t compareWifi()
	{
		answer = joined(12, { "Home", "Cafe", "yes", "no", ":", ":", "\\:", "\\\\", "\\", "\n", "\n", "\r\n", " ", "\xC3\xA9", "yes:", "no:" });
		const auto networks = SystemServices::Wifi::networks(false);
		CHECK(networks == OldServices::Wifi::networks(false), answer);
		CHECK(SystemServices::Wifi::connectedSsid() == OldServices::Wifi::connectedSsid(), answer);
		CHECK(SystemServices::TimeZone::list() == OldServices::TimeZone::list(), answer);
		CHECK(SystemServices::TimeZone::current() == OldServices::TimeZone::current(), answer);
		return networks.size();
	}

	size_t compareBluetooth()
	{
		answers["devices"] = joined(8, { "Device A1 Pad\n", "Device A2\n", "Device A3 A3\r\n", "Device ", "Device  x\n", "other\n", "Device A4 <Pad> \"&\"\n" });
		answer = joined(10, { "\tName: Pad\n", "\tAlias: My: pad\n", "\tAlias: \n", "Name: A1\n", "\tIcon: input-gaming\n", "\tPaired: yes\n", "\tPaired: no\n", "\tConnected: yes\r\n", "\tConnected: Yes\n", " : \n", "Icon:x\n", "\n" });
		const auto devices = SystemServices::Bluetooth::devices();
		const auto old = OldServices::Bluetooth::devices();
		CHECK(devices.size() == old.size(), answers["devices"]);
		for (size_t i = 0; i < devices.size() && i < old.size(); ++i)
		{
			CHECK(devices[i].paired == old[i].paired && devices[i].connected == old[i].connected, answer);
			CHECK(devices[i].address == old[i].address && devices[i].name == old[i].name && devices[i].icon == old[i].icon, answer);
		}
		return devices.size();
	}

	std::string randomField(const char* name, std::initializer_list<const char*> values)
	{
		return generator() % 5 == 0 ? "" : "\"" + std::string(name) + "\":" + pick(values) + ",";
	}

	std::string randomSound()
	{
		std::string text = pick({ "[", "[", "[", "[", "[", "[", "[", "{" });
		for (size_t count = generator() % 4; count > 0; --count)
		{
			text += "{" + randomField("name", { "\"a\"", "\"b\"", "\"c\"", "\"\"", "1" }) + randomField("description", { "\"Sound\"", "\"\"", "null" }) + randomField("active_profile", { "\"off\"", "\"\"", "\"hdmi\"", "2" });
			text += randomField("properties", { "{\"device.name\":\"a\"}", "{\"device.name\":\"b\",\"device.description\":\"Card\"}", "{\"device.description\":\"\"}", "{}", "3", "null" });
			text += randomField("profiles", { "{\"off\":{\"description\":\"Off\",\"available\":true},\"on\":{\"available\":false}}", "{\"x\":{},\"y\":1,\"z\":{\"available\":\"no\"}}", "[{\"description\":\"a\"}]", "{}", "null" });
			text += "\"index\":1}" + std::string(count > 1 ? "," : "");
		}
		return text + pick({ "]", "]", "]", "]", "]", "]", "]", "}" });
	}

	size_t compareSound()
	{
		answers["sinks"] = randomSound();
		answers["cards"] = randomSound();
		answer = pick({ "a\n", "b\n", " a \n", "\n", "", "c\nb\n" });
		const std::string text = answers["sinks"] + "\n" + answers["cards"];
		const auto profiles = SystemServices::Audio::profiles();
		CHECK(profiles == OldServices::Audio::profiles(), text);
		CHECK(SystemServices::Audio::outputs() == OldServices::Audio::outputs(), text);
		CHECK(SystemServices::Audio::currentOutput() == OldServices::Audio::currentOutput(), answer);
		CHECK(SystemServices::Audio::currentProfile() == OldServices::Audio::currentProfile(), text);
		return profiles.size() - 1;
	}

	size_t compareKeyboard(const std::string& folder)
	{
		const std::string names = joined(12, { "! layout\n", "! variant\n", "! variant \r\n", "! option\n", "!x\n", "  us    English (US)\n", "  fr    french\n", "  de\tGerman\r\n", "  xx\n", "  azerty   fr: French (AZERTY)\n", "  bepo  fr:\n", " dvorak  us: English: Dvorak\n", "\n", "   \n", "  a  \xC3\x89t\xC3\xA9\n", "  b  \xC3\xA9t\xC3\xA9\n", "end" });
		std::ofstream(folder + "/rules/evdev.lst", std::ios::trunc) << names;
		answer = joined(8, { "us\n", "FR\n", "de\r\n", "\n", " X11 Layout: fr,us\n", "X11 Layout:us\n", " X11 Variant: azerty,\n", "X11 Variant: \n", "b", "  X11 Layout  :  \n" });
		const auto layouts = SystemServices::Keyboard::layouts();
		CHECK(layouts == OldServices::Keyboard::layouts(), names + answer);
		for (const char* layout : { "", "fr", "us" })
			CHECK(SystemServices::Keyboard::variants(layout) == OldServices::Keyboard::variants(layout), names + answer);
		CHECK(SystemServices::Keyboard::currentLayout() == OldServices::Keyboard::currentLayout(), answer);
		CHECK(SystemServices::Keyboard::currentVariant() == OldServices::Keyboard::currentVariant(), answer);
		return layouts.size();
	}

	bool compareAccess()
	{
		const std::string address = pick({ "127.0.0.1", "::1", "::ffff:127.0.0.1", "192.168.1.20", "" });
		const std::string host = joined(1, { " ", "" }) + pick({ "localhost", "LocalHost:1234", "127.0.0.1:80", "[::1]:1234", "[::1", "::1", "evil.example", "", "[]", "localhost.evil:1" });
		// "user:pw", ":s3cr\u20ACt", "pw", "user:", "a:b:c", and parts that are not base64
		const std::string given = pick({ "Basic ", "Basic ", "Basic ", "basic ", "Bearer ", "" }) + pick({ "dXNlcjpwdw==", "OnMzY3Ligqx0", "cHc=", "dXNlcjo=", "YTpiOmM=", "dXNl\ncjpwdw", "dXNlcjpwdw=x", "", "*" }) + joined(1, { "AA", "=" });
		const std::string password = pick({ "pw", "s3cr\xE2\x82\xACt", "b:c", "", "p", "pw2" });
		const HttpFileAccess::Access access = HttpFileAccess::check(address, host, given, password);
		CHECK(access == OldHttpFileAccess::check(address, host, given, password), address + " " + host + " " + given + " " + password);
		return access == HttpFileAccess::Access::Granted;
	}

	bool comparePath(const std::string& folder)
	{
		const std::string root = folder + pick({ "/root", "/root", "/root/", "/root/sub", "/link", "/missing", "/root/file" });
		std::string relative = joined(6, { "sub", "file", "new", "/", "/", "/", "\\", ".", "..", "out", "in", "nowhere", "/sub/", "in/", "out/" });
		if (generator() % 50 == 0)
			relative += '\0';
		const bool mustExist = generator() % 2 == 0;
		std::string path = "before";
		std::string old = "before";
		const bool found = HttpFileAccess::resolvePath(root, relative, path, mustExist);
		CHECK(found == OldHttpFileAccess::resolvePath(root, relative, old, mustExist) && path == old, root + " " + relative);
		return found;
	}

	void makeFiles(const std::string& folder)
	{
		fs::create_directories(folder + "/rules");
		fs::create_directories(folder + "/root/sub/sub");
		fs::create_directories(folder + "/root2");
		std::ofstream(folder + "/root/file") << "file";
		std::ofstream(folder + "/root/sub/file") << "file";
		fs::create_directory_symlink(folder + "/root", folder + "/link");
		fs::create_directory_symlink(folder + "/root2", folder + "/root/out");
		fs::create_directory_symlink(folder + "/root/sub", folder + "/root/in");
		fs::create_symlink(folder + "/missing", folder + "/root/nowhere");
	}
}   // namespace

// The commands of the system, with made-up answers
namespace SystemServices
{
	bool hasCommand(const std::string& name)
	{
		return !name.empty();
	}

	int run(const std::vector<std::string>& argv, std::string* output)
	{
		if (output != nullptr)
			*output = answers.contains(argv.back()) ? answers[argv.back()] : answer;
		return exitCode;
	}

	namespace Detail
	{
		pid_t spawn(const std::vector<std::string>&, int*)
		{
			return -1;
		}

		int waitFor(pid_t)
		{
			return -1;
		}
	}   // namespace Detail
}   // namespace SystemServices

int main()
{
	struct TempFolder
	{
		std::string path;
		~TempFolder()
		{
			std::error_code error;
			fs::remove_all(path, error);
		}
	};

	std::string pattern = (fs::temp_directory_path() / "es-services-parity-XXXXXX").string();
	if (mkdtemp(pattern.data()) == nullptr)
		return 1;
	const TempFolder temp{ pattern };
	const std::string& folder = temp.path;
	makeFiles(folder);
	setenv("XKB_CONFIG_ROOT", folder.c_str(), 1);

	size_t items = 0;
	size_t granted = 0;
	size_t paths = 0;
	for (int i = 0; i < 20000; ++i)
	{
		exitCode = generator() % 20 == 0 ? 1 : 0;
		answers.clear();
		items += compareWifi() + compareBluetooth();
		answers.clear();
		items += compareSound();
		answers.clear();
		items += compareKeyboard(folder);
		granted += compareAccess() ? 1 : 0;
		paths += comparePath(folder) ? 1 : 0;
	}

	std::printf("%zu items in the answers, %zu granted, %zu paths\n", items, granted, paths);
	CHECK(items > 20000 && granted > 2000 && paths > 2000, "the made-up data is not varied enough");
	std::printf(failures == 0 ? "all tests passed\n" : "%d failures\n", failures);
	return failures == 0 ? 0 : 1;
}
