// The C++ code that the rules of the RomM media cache/worker lot replaced. Kept verbatim where possible for the parity
// tests.
#include "reference/OldMediaCacheRules.h"

#include <algorithm>
#include <cctype>
#include <deque>

namespace OldMediaCacheRules
{
	std::vector<std::string> demandQueue(std::vector<std::string> queue, const std::string& path)
	{
		std::deque<std::string> state(queue.begin(), queue.end());
		state.erase(std::remove_if(state.begin(), state.end(), [&path](const std::string& r)
		                { return r == path; }),
		    state.end());
		state.push_front(path);
		while (state.size() > 50)
			state.pop_back();
		return { state.begin(), state.end() };
	}

	uint8_t applyTarget(int type, int imageIndex, bool imageOnly, bool hasImage)
	{
		if (imageIndex == type)
			return 1;   // Image
		if (!imageOnly && !(type == 0 && imageIndex >= 0 && hasImage))
			return 2;   // Metadata
		return 0;
	}

	bool workerAcceptsRequest(bool usable, const std::string& configuredBaseUrl, const std::string& requestBaseUrl)
	{
		return usable && configuredBaseUrl == requestBaseUrl;
	}

	uint8_t workerStep(bool stopped, bool fileExists)
	{
		if (stopped)
			return 0;   // Stop
		if (fileExists)
			return 1;   // Skip
		return 2;       // Download
	}

	bool workerResult(bool ok, bool fileExists)
	{
		// Original: if (!res.ok() && !exists(file, false)) continue;
		return ok || fileExists;
	}

	uint8_t syncMediaStart(bool cancelled, bool fetches, uint64_t projected, uint64_t admit)
	{
		if (cancelled)
			return 0;   // Stop the rest
		if (!fetches)
			return 1;   // Skip
		if (projected >= admit)
			return 1;   // Skip
		return 2;       // Download
	}

	bool syncMediaProgress(int32_t done, int32_t total)
	{
		return done == 1 || done % 10 == 0 || done == total;
	}

	int32_t syncMediaFailureLimit()
	{
		return 20;
	}

	bool syncMediaFailuresStop(int32_t failures, int32_t fetched)
	{
		return failures >= 20 && fetched == 0;
	}

	bool syncMediaNotifies(int32_t fetched)
	{
		return fetched > 0;
	}

	int32_t backgroundWorkers(int32_t cores, double load)
	{
		if (cores <= 0)
			cores = 1;

		// Leave a core to the UI, never more than 4 connections to the server
		int workers = std::max(1, std::min(4, cores - 1));
		if (load >= cores * 0.75)
			workers = 1;
		else if (load >= cores * 0.5)
			workers = std::max(1, workers / 2);
		return workers;
	}

	int32_t runWorkers(size_t count, int32_t workers)
	{
		if (count == 0)
			return 0;
		return std::max(1, std::min(workers, (int)count));
	}

	bool waitsForGame(bool gameRunning, bool paused, bool stop, bool aborted)
	{
		return (gameRunning || paused) && !stop && !aborted;
	}

	bool workContinues(bool stop, bool aborted)
	{
		return !stop && !aborted;
	}

	bool isWorkItem(size_t index, size_t count)
	{
		return index < count;
	}

	// RommSyncData.cpp (coverPath), before it moved to Rust, and the /api/ test of the media workers.
	static bool startsWith(const std::string& text, const std::string& start)
	{
		return text.size() >= start.size() && text.compare(0, start.size(), start) == 0;
	}

	static std::string encodeUrlChars(const std::string& url)
	{
		static const char* const hex = "0123456789ABCDEF";
		static const std::string allowed = "-._~!$&'()*+,;=:@/?%";

		std::string ret;
		ret.reserve(url.size() + 16);

		for (unsigned char c : url)
		{
			if (isalnum(c) || allowed.find((char)c) != std::string::npos)
				ret += (char)c;
			else
			{
				ret += '%';
				ret += hex[(unsigned)c >> 4u];
				ret += hex[(unsigned)c & 15u];
			}
		}
		return ret;
	}

	static std::string coverPath(const std::string& coverUrl)
	{
		if (coverUrl.empty() || startsWith(coverUrl, "http://") || startsWith(coverUrl, "https://"))
			return "";   // external URLs are never fetched (the RomM token must stay on the RomM server)

		static const std::string prefix = "/assets/romm/resources";

		std::string path = coverUrl;
		if (path.find(prefix) == std::string::npos)
		{
			while (!path.empty() && path[0] == '/')
				path = path.substr(1);

			path = prefix + "/" + path;
		}
		else if (path[0] != '/')
			path = "/" + path;

		return encodeUrlChars(path);
	}

	std::string mediaDownloadPath(const std::string& url)
	{
		return startsWith(url, "/api/") ? url : coverPath(url);
	}

	std::vector<int32_t> missingTypes(const std::vector<int32_t>& types, const std::vector<std::string>& directories,
	    const std::vector<std::string>& files, bool (*exists)(const std::string& path))
	{
		std::vector<int32_t> missing;
		for (const int32_t type : types)
		{
			const std::string& file = files[type];
			if (!file.empty() && !exists(directories[type] + "/" + file))
				missing.push_back(type);
		}
		return missing;
	}

	std::vector<std::string> fetchedWithRom(const std::vector<std::string>& directories, const std::vector<std::string>& files,
	    const std::vector<std::string>& urls, const std::vector<uint8_t>& wanted, bool fresh, bool (*exists)(const std::string& path))
	{
		std::vector<std::string> fetched;
		for (size_t i = 0; i < files.size(); ++i)
		{
			if (wanted[i] == 0 || files[i].empty())
				continue;

			const std::string file = directories[i] + "/" + files[i];
			if (!fresh && exists(file))
				continue;

			fetched.push_back(std::to_string(i) + "|" + directories[i] + "|" + file + "|" + mediaDownloadPath(urls[i]) + "|" + (fresh ? "1" : "0"));
		}
		return fetched;
	}
}   // namespace OldMediaCacheRules
