// Unit tests for the Azahar state hotkey timestamp update.

#include "StateHotkey.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, const char* file, int line)
	{
		if (!condition)
		{
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", file, line, expression);
			++failures;
		}
	}

#define CHECK(x) check((x), #x, __FILE__, __LINE__)

	class TempDir
	{
	  public:
		TempDir()
		{
			const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
			mPath = std::filesystem::temp_directory_path() / ("es-hotkey-tests-" + std::to_string(stamp));
			std::filesystem::create_directories(mPath);
		}

		~TempDir()
		{
			std::error_code error;
			std::filesystem::remove_all(mPath, error);
		}

		std::filesystem::path path(const std::string& name) const
		{
			return mPath / name;
		}

	  private:
		std::filesystem::path mPath;
	};

	void putLe64(std::vector<unsigned char>& data, std::size_t offset, std::uint64_t value)
	{
		for (int i = 0; i < 8; ++i)
			data[offset + i] = static_cast<unsigned char>((value >> (8u * i)) & 0xFFu);
	}

	std::uint64_t readLe64(const std::vector<unsigned char>& data, std::size_t offset)
	{
		std::uint64_t value = 0;
		for (int i = 7; i >= 0; --i)
			value = (value << 8u) | data[offset + i];
		return value;
	}

	std::vector<unsigned char> cstHeader()
	{
		std::vector<unsigned char> data(256, 0);
		std::memcpy(data.data(), "CST\x1B", 4);
		putLe64(data, 32, 123);
		return data;
	}

	void writeFile(const std::filesystem::path& path, const std::vector<unsigned char>& data)
	{
		std::ofstream file(path, std::ios::binary);
		file.write(reinterpret_cast<const char*>(data.data()), (std::streamsize)data.size());
	}

	std::vector<unsigned char> readFile(const std::filesystem::path& path)
	{
		std::ifstream file(path, std::ios::binary);
		return std::vector<unsigned char>(std::istreambuf_iterator<char>(file), {});
	}

	void testSlotTimeIsBumped(TempDir& temp)
	{
		writeFile(temp.path("state.cst"), cstHeader());
		StateHotkey hotkey(temp.path("state.cst").string(), 1, "azahar");
		CHECK(hotkey.enabled());
		CHECK(readLe64(readFile(temp.path("state.cst")), 32) > 123);
	}

	void testQuickSlotIsUntouched(TempDir& temp)
	{
		writeFile(temp.path("quick.cst"), cstHeader());
		StateHotkey hotkey(temp.path("quick.cst").string(), 0, "azahar");
		CHECK(hotkey.enabled());
		CHECK(readLe64(readFile(temp.path("quick.cst")), 32) == 123);
	}

	void testAutosaveSlotIsIgnored(TempDir& temp)
	{
		writeFile(temp.path("auto.cst"), cstHeader());
		StateHotkey hotkey(temp.path("auto.cst").string(), -1, "azahar");
		CHECK(!hotkey.enabled());
		CHECK(readLe64(readFile(temp.path("auto.cst")), 32) == 123);
	}

	void testOtherEmulatorIsIgnored(TempDir& temp)
	{
		writeFile(temp.path("other.cst"), cstHeader());
		StateHotkey hotkey(temp.path("other.cst").string(), 1, "retroarch");
		CHECK(!hotkey.enabled());
		CHECK(readLe64(readFile(temp.path("other.cst")), 32) == 123);
	}

	void testInvalidHeaderDisablesLoading(TempDir& temp)
	{
		std::vector<unsigned char> data(256, 0);
		writeFile(temp.path("bad.cst"), data);
		StateHotkey hotkey(temp.path("bad.cst").string(), 1, "azahar");
		CHECK(!hotkey.enabled());
	}
}   // namespace

int main()
{
	TempDir temp;

	testSlotTimeIsBumped(temp);
	testQuickSlotIsUntouched(temp);
	testAutosaveSlotIsIgnored(temp);
	testOtherEmulatorIsIgnored(temp);
	testInvalidHeaderDisablesLoading(temp);

	if (failures)
		std::fprintf(stderr, "%d check(s) failed\n", failures);
	else
		std::printf("state hotkey tests passed\n");
	return failures ? 1 : 0;
}
