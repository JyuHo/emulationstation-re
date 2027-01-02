// What would make a story change each time.
//
// The files of a folder come in the order of the disk, which is not the same one in /tmp and on another computer. A program
// that has this file always reads a folder in the order of the names, in C++ as in Rust: both go through the C library.

#include <algorithm>
#include <cstring>
#include <dirent.h>
#include <dlfcn.h>
#include <map>
#include <mutex>
#include <random>
#include <vector>

namespace
{
	template <typename Entry>
	struct Folder
	{
		std::vector<Entry> entries;
		size_t next = 0;
	};

	std::mutex mutex;

	template <typename Entry>
	std::map<DIR*, Folder<Entry>>& folders()
	{
		static std::map<DIR*, Folder<Entry>> opened;
		return opened;
	}

	template <typename Entry>
	Entry* read(DIR* folder, const char* name)
	{
		static auto* const real = reinterpret_cast<Entry* (*)(DIR*)>(dlsym(RTLD_NEXT, name));
		const std::unique_lock<std::mutex> lock(mutex);
		const auto [found, isNew] = folders<Entry>().try_emplace(folder);
		auto& [entries, next] = found->second;
		if (isNew)
		{
			while (const Entry* entry = real(folder))
			{
				Entry copy{};
				std::memcpy(&copy, entry, std::min<size_t>(entry->d_reclen, sizeof(copy)));
				entries.push_back(copy);
			}
			std::ranges::sort(entries, [](const Entry& left, const Entry& right)
			    { return std::strcmp(left.d_name, right.d_name) < 0; });
		}
		return next < entries.size() ? &entries[next++] : nullptr;
	}
}   // namespace

extern "C" dirent* readdir(DIR* folder)
{
	return read<dirent>(folder, "readdir");
}

extern "C" dirent64* readdir64(DIR* folder)
{
	return read<dirent64>(folder, "readdir64");
}

extern "C" int closedir(DIR* folder)
{
	static auto* const real = reinterpret_cast<int (*)(DIR*)>(dlsym(RTLD_NEXT, "closedir"));
	{
		const std::unique_lock<std::mutex> lock(mutex);
		folders<dirent>().erase(folder);
		folders<dirent64>().erase(folder);
	}
	return real(folder);
}

// ES shows a game that it takes at random: always the same one here
std::random_device::result_type std::random_device::_M_getval()
{
	return 7;
}
