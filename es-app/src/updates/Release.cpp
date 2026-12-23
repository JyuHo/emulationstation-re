#include "updates/Release.h"

// Release manifest of the self updater: parses the JSON served next to the binaries and compares
// version strings, including the "v" prefix, release candidates and git-describe suffixes such as
// "12-gabc123". Packages are accepted only with a safe file name and a sha256 checksum.

#include "utils/JsonDocument.h"

#include <algorithm>
#include <cctype>
#include <regex>
#include <vector>

namespace selfupdate
{
	namespace
	{
		bool fail(std::string* error, const std::string& why)
		{
			if (error)
				*error = why;
			return false;
		}

		struct Parsed
		{
			std::vector<long> numbers;
			int kind = 0;          // -1 pre-release, 0 release, 1 after the release (git describe)
			long commits = 0;      // kind 1: commits after the tag
			std::string suffix;    // kind -1: compared as text (rc1 < rc2)
		};

		Parsed parse(std::string v)
		{
			Parsed p;
			if (!v.empty() && (v[0] == 'v' || v[0] == 'V'))
				v.erase(0, 1);

			size_t i = 0;
			while (i < v.size() && std::isdigit((unsigned char)v[i]))
			{
				long n = 0;
				while (i < v.size() && std::isdigit((unsigned char)v[i]))
					n = n * 10 + (v[i++] - '0');
				p.numbers.push_back(n);

				if (i + 1 < v.size() && v[i] == '.' && std::isdigit((unsigned char)v[i + 1]))
					++i;
				else
					break;
			}

			std::string rest = v.substr(i);
			if (!rest.empty() && (rest[0] == '-' || rest[0] == '+' || rest[0] == '.' || rest[0] == '~'))
				rest.erase(0, 1);

			static const std::regex describe("^([0-9]+)-g[0-9a-f]+(-dirty)?$");
			std::smatch m;
			if (rest.empty())
				p.kind = 0;
			else if (std::regex_match(rest, m, describe))
			{
				p.kind = 1;
				p.commits = std::stol(m[1].str());
			}
			else
			{
				p.kind = -1;
				p.suffix = rest;
			}
			return p;
		}
	}   // namespace

	int compareVersions(const std::string& a, const std::string& b)
	{
		auto pa = parse(a);
		auto pb = parse(b);

		size_t count = std::max(pa.numbers.size(), pb.numbers.size());
		for (size_t i = 0; i < count; ++i)
		{
			long na = i < pa.numbers.size() ? pa.numbers[i] : 0;
			long nb = i < pb.numbers.size() ? pb.numbers[i] : 0;
			if (na != nb)
				return na < nb ? -1 : 1;
		}

		if (pa.kind != pb.kind)
			return pa.kind < pb.kind ? -1 : 1;
		if (pa.kind == 1 && pa.commits != pb.commits)
			return pa.commits < pb.commits ? -1 : 1;
		if (pa.kind == -1 && pa.suffix != pb.suffix)
			return pa.suffix < pb.suffix ? -1 : 1;
		return 0;
	}

	std::optional<Release> parseRelease(const std::string& json, std::string* error)
	{
		Utils::Json::Document doc;
		const bool isRead = doc.parse(json);
		const Utils::Json::Value root = doc.root();
		if (!isRead || !root.isObject())
		{
			fail(error, "not a JSON object");
			return std::nullopt;
		}

		if (root["format"].integer(FORMAT - 1) != FORMAT)
		{
			fail(error, "unknown format");
			return std::nullopt;
		}

		Release release;
		release.version = root["version"].text();
		if (!release.version.empty() && release.version[0] == 'v')
			release.version.erase(0, 1);
		release.tag = root["tag"].text();
		release.date = root["date"].text();
		release.url = root["url"].text();

		if (release.version.empty() || !std::isdigit((unsigned char)release.version[0]))
		{
			fail(error, "no version");
			return std::nullopt;
		}

		static const std::regex sha256("^[0-9a-f]{64}$");
		const Utils::Json::Value packages = root["packages"];
		for (const Utils::Json::Value& item : packages.isObject() ? packages.children() : std::vector<Utils::Json::Value>())
		{
			Package package;
			package.file = item["file"].text();
			package.sha256 = item["sha256"].text();
			package.size = static_cast<uint64_t>(std::max<int64_t>(0, item["size"].integer()));

			if (package.file.empty() || package.file.find('/') != std::string::npos || !std::regex_match(package.sha256, sha256))
				continue;

			release.packages[item.name()] = package;
		}

		return release;
	}
}
