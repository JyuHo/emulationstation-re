// Embedded catalog format: the helpers read optional JSON members without throwing, and the parsers
// reject every entry that could escape its directory or be installed without a checksum. The
// installed list is serialized in the same style, so both documents round-trip.
#include "catalog/EmulatorCatalog.h"

#include "utils/JsonDocument.h"

#include <algorithm>
#include <cctype>
#include <sys/utsname.h>

namespace catalog
{
	using Utils::Json::Value;

	namespace
	{
		// Readers for the optional members of the catalog objects: a missing or mistyped member gives
		// the neutral value, which lets the parsers below accept older catalogs.
		std::string str(const Value& obj, const char* name)
		{
			return obj[name].text();
		}

		uint64_t uint(const Value& obj, const char* name)
		{
			const int64_t value = obj[name].integer();
			return value > 0 ? static_cast<uint64_t>(value) : 0;
		}

		std::vector<Value> array(const Value& value)
		{
			return value.isArray() ? value.children() : std::vector<Value>();
		}

		std::vector<std::string> strings(const Value& obj, const char* name)
		{
			std::vector<std::string> ret;
			for (const Value& v : array(obj[name]))
				if (v.isText())
					ret.push_back(v.text());
			return ret;
		}

		bool isHttps(const std::string& url) { return url.rfind("https://", 0) == 0; }

		// A logo may be relative to catalog.json, like the theme screenshots of the theme catalog
		std::string resolveUrl(const std::string& url, const std::string& base)
		{
			if (url.empty() || url.find("://") != std::string::npos)
				return isHttps(url) ? url : "";

			auto slash = base.rfind('/');
			if (slash == std::string::npos || url.find("..") != std::string::npos)
				return "";

			return base.substr(0, slash + 1) + url;
		}

		// One build of an emulator: flatpak references are validated as ids, the other kinds must carry
		// an https URL and a sha256, and archives also need the executable to launch.
		std::optional<Build> parseBuild(const Value& b)
		{
			if (!b.isObject())
				return std::nullopt;

			Build build;
			auto type = str(b, "type");
			if (type == "flatpak")
			{
				build.type = BuildType::Flatpak;
				build.ref = str(b, "ref");
				build.remote = str(b, "remote");
				if (build.remote.empty())
					build.remote = "flathub";
				if (!isSafeId(build.ref) || !isSafeId(build.remote))
					return std::nullopt;
				return build;
			}

			if (type == "appimage")
				build.type = BuildType::AppImage;
			else if (type == "archive")
				build.type = BuildType::Archive;
			else
				return std::nullopt; // a type added after this version of ES

			build.url = str(b, "url");
			build.version = str(b, "version");
			build.sha256 = str(b, "sha256");
			build.size = uint(b, "size");
			build.exec = str(b, "exec");

			// Never install something that cannot be checked
			if (!isHttps(build.url) || build.sha256.size() != 64)
				return std::nullopt;
			if (build.type == BuildType::Archive && build.exec.empty())
				return std::nullopt;

			return build;
		}

		void parseItems(const Value& items, std::map<std::string, InstalledItem>& out)
		{
			if (!items.isObject())
				return;

			for (const Value& m : items.children())
			{
				const std::string id = m.name();
				if (!m.isObject() || !isSafeId(id))
					continue;

				InstalledItem item;
				item.type = str(m, "type");
				item.version = str(m, "version");
				item.path = str(m, "path");
				item.ref = str(m, "ref");
				item.command = strings(m, "command");
				out[id] = item;
			}
		}

		void writeItems(const Value& json, const std::map<std::string, InstalledItem>& items)
		{
			json.setObject();
			for (auto& [id, item] : items)
			{
				const Value entry = json.getOrAdd(id);
				entry.getOrAdd("type").setText(item.type);
				entry.getOrAdd("version").setText(item.version);
				if (!item.path.empty())
					entry.getOrAdd("path").setText(item.path);
				if (!item.ref.empty())
					entry.getOrAdd("ref").setText(item.ref);
				for (auto& argument : item.command)
					entry.getOrAdd("command").append().setText(argument);
			}
		}
	}

	bool isSafeId(const std::string& id)
	{
		if (id.empty() || id.size() > 128 || id[0] == '.' || id[0] == '-')
			return false;

		return std::all_of(id.begin(), id.end(), [](char c)
		{
			return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
		});
	}

	std::string typeName(BuildType type)
	{
		switch (type)
		{
		case BuildType::AppImage: return "appimage";
		case BuildType::Archive: return "archive";
		case BuildType::Flatpak: return "flatpak";
		}
		return "";
	}

	std::string hostArchitecture()
	{
		struct utsname name;
		if (uname(&name) != 0)
			return "";

		std::string arch = name.machine;
		if (arch == "arm64")
			return "aarch64";
		if (arch == "amd64")
			return "x86_64";
		return arch;
	}

	const Emulator* Catalog::findEmulator(const std::string& id) const
	{
		for (auto& e : emulators)
			if (e.id == id)
				return &e;
		return nullptr;
	}

	const Core* Catalog::findCore(const std::string& id) const
	{
		for (auto& c : cores)
			if (c.id == id)
				return &c;
		return nullptr;
	}

	// Reads a catalog document: unknown formats and duplicate ids are dropped, and an emulator stays
	// only when it has at least one build for the requested architecture.
	std::optional<Catalog> parseCatalog(const std::string& json, const std::string& arch, const std::string& catalogUrl, std::string* error)
	{
		auto fail = [error](const std::string& why) -> std::optional<Catalog>
		{
			if (error)
				*error = why;
			return std::nullopt;
		};

		Utils::Json::Document doc;
		const bool isRead = doc.parse(json);
		const Value root = doc.root();
		if (!isRead || !root.isObject())
			return fail("not a JSON object");

		const Value format = root["format"];
		if (!format.isInteger())
			return fail("no format");
		if (format.integer() != FORMAT)
			return fail("unsupported catalog format " + std::to_string(format.integer()));

		Catalog catalog;

		for (const Value& e : array(root["standalone"]))
		{
			Emulator emu;
			emu.id = str(e, "id");
			emu.name = str(e, "name");
			if (!isSafeId(emu.id) || emu.name.empty() || catalog.findEmulator(emu.id))
				continue;

			emu.description = str(e, "description");
			emu.homepage = str(e, "homepage");
			emu.license = str(e, "license");
			emu.logo = resolveUrl(str(e, "logo"), catalogUrl);
			emu.systems = strings(e, "systems");
			emu.binaries = strings(e, "binaries");
			std::erase_if(emu.binaries, [](const std::string& b)
			    { return !isSafeId(b); });

			for (const Value& b : array(e["builds"][arch]))
				if (auto build = parseBuild(b))
					emu.builds.push_back(*build);

			if (!emu.builds.empty())
				catalog.emulators.push_back(std::move(emu));
		}

		const Value cores = root["cores"];
		auto info = str(cores, "info");
		if (isHttps(info))
			catalog.coreInfoUrl = info;

		for (const Value& c : array(cores["items"]))
		{
			Core core;
			core.id = str(c, "id");
			core.name = str(c, "name");
			if (!isSafeId(core.id) || core.name.empty() || catalog.findCore(core.id))
				continue;

			core.description = str(c, "description");
			core.systems = strings(c, "systems");

			const Value build = c["builds"][arch];
			core.url = str(build, "url");
			core.version = str(build, "version");
			if (isHttps(core.url))
				catalog.cores.push_back(std::move(core));
		}

		// Case-insensitive, so that melonDS and xemu do not end up after every capitalized name
		auto byName = [](const auto& a, const auto& b)
		{
			return std::lexicographical_compare(a.name.begin(), a.name.end(), b.name.begin(), b.name.end(),
				[](unsigned char x, unsigned char y) { return std::tolower(x) < std::tolower(y); });
		};
		std::stable_sort(catalog.emulators.begin(), catalog.emulators.end(), byName);
		std::stable_sort(catalog.cores.begin(), catalog.cores.end(), byName);

		return catalog;
	}

	const Build* preferredBuild(const Emulator& emulator, bool flatpakAvailable)
	{
		for (auto& b : emulator.builds)
			if (b.type != BuildType::Flatpak || flatpakAvailable)
				return &b;
		return nullptr;
	}

	State emulatorState(const Emulator& emulator, const Installed& installed, bool flatpakAvailable, bool foundInPath)
	{
		auto it = installed.emulators.find(emulator.id);
		if (it == installed.emulators.end())
			return foundInPath ? State::System : State::Available;

		// Flatpak updates its own applications
		if (it->second.type == "flatpak")
			return State::Installed;

		auto build = preferredBuild(emulator, flatpakAvailable);
		if (build && typeName(build->type) == it->second.type && build->version != it->second.version)
			return State::UpdateAvailable;

		return State::Installed;
	}

	State coreState(const Core& core, const Installed& installed, bool foundInSystem)
	{
		auto it = installed.cores.find(core.id);
		if (it == installed.cores.end())
			return foundInSystem ? State::System : State::Available;

		return it->second.version != core.version ? State::UpdateAvailable : State::Installed;
	}

	Installed Installed::parse(const std::string& json)
	{
		Installed ret;

		Utils::Json::Document doc;
		if (!doc.parse(json))
			return ret;

		parseItems(doc.root()["emulators"], ret.emulators);
		parseItems(doc.root()["cores"], ret.cores);
		return ret;
	}

	std::string Installed::toJson() const
	{
		Utils::Json::Document doc;
		const Value root = doc.root();
		root.getOrAdd("format").setInteger(FORMAT);
		writeItems(root.getOrAdd("emulators"), emulators);
		writeItems(root.getOrAdd("cores"), cores);
		return doc.toString(2) + "\n";
	}
}
