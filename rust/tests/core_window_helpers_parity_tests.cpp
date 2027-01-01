// Compares the residual rules of WindowInit/WindowTheme, GuiMsgBox, GuiInputConfig, GuiDetectDevice,
// WebImageComponent and the small helpers of StringUtil, math vectors, Randomizer, JsonLoose, XmlNode and
// ZipFile with the C++ code they replaced. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_core_helpers.h"
#include "es_rust_detect_device.h"
#include "es_rust_input_config.h"
#include "es_rust_message.h"
#include "es_rust_web_image.h"
#include "es_rust_window_dispatch.h"
#include "math/Vector2f.h"
#include "math/Vector3f.h"
#include "math/Vector4f.h"
#include "utils/JsonDocument.h"
#include "utils/JsonLoose.h"
#include "utils/Randomizer.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "utils/XmlDocument.h"
#include "utils/XmlNode.h"
#include "utils/ZipFile.h"
#include "utils/md5.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <limits>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace
{
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20270102);

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	template<typename T, size_t N>
	const T& one(const T (&items)[N])
	{
		return items[below(N)];
	}

	template<typename T>
	const T& one(const std::vector<T>& items)
	{
		return items[static_cast<size_t>(below(static_cast<int>(items.size())))];
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 20)
			std::printf("FAILED %s\n", what.c_str());
	}

	uint32_t bits(float value)
	{
		uint32_t out;
		std::memcpy(&out, &value, sizeof(out));
		return out;
	}

	bool sameFloat(float first, float second)
	{
		if (std::isnan(first) && std::isnan(second))
			return true;
		return bits(first) == bits(second);
	}

	std::string randomText(const std::vector<std::string>& pieces, size_t most)
	{
		std::string out;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			out += one(pieces);
		return out;
	}

	float randomFloat()
	{
		const int value = below(200001) - 100000;
		return static_cast<float>(value) / 37.0f;
	}

	float oldClamp(float low, float high, float value)
	{
		const float minimum = value < high ? value : high;
		return minimum > low ? minimum : low;
	}

	float oldLerp(float start, float end, float fraction)
	{
		return start + ((end - start) * oldClamp(0.0f, 1.0f, fraction));
	}

	void windowHelpers()
	{
		check(es_window_clock_color() == 0x777777FF, "clock color");
		const int screens[] = { 1, 640, 1280, 1920, 3840, 800 };
		const int heights[] = { 1, 480, 720, 1080, 2160, 600 };
		for (int i = 0; i < 2000; ++i)
		{
			const int width = one(screens);
			const int height = one(heights);
			const float font = static_cast<float>(below(20000)) / 100.0f;
			const EsWindowClockPlacement place = es_window_clock_placement(width, height, font);
			const float x = static_cast<float>(width * 0.94);
			const float y = static_cast<float>(height * 0.9965 - font);
			const float w = static_cast<float>(width * 0.05);
			check(sameFloat(place.x, x) && sameFloat(place.y, y) && sameFloat(place.width, w) && place.height == 0.0f, "clock placement");
		}

		for (unsigned mask = 0; mask < 32; ++mask)
		{
			const bool hasClock = mask & 1;
			const bool hasHelp = mask & 2;
			const bool hasTextColor = mask & 4;
			const bool hasFontPath = mask & 8;
			const bool hasFontSize = mask & 16;
			const EsWindowClockFallback fallback = es_window_clock_fallback(hasClock, hasHelp, hasTextColor, hasFontPath, hasFontSize);
			const bool useHelp = !hasClock && hasHelp;
			check(fallback.useColor == (useHelp && hasTextColor) && fallback.useFont == (useHelp && (hasFontPath || hasFontSize)), "clock fallback");
		}

		const float zs[] = { -2.0f, -1.0f, 0.0f, 0.5f, 1.0f, 2.0f, 2.0f };
		struct Extra
		{
			float z;
			int id;
		};
		for (int i = 0; i < 2000; ++i)
		{
			const size_t count = static_cast<size_t>(below(12));
			std::vector<Extra> extras(count);
			std::vector<Extra*> pointers(count);
			for (size_t place = 0; place < count; ++place)
			{
				extras[place] = { one(zs), static_cast<int>(place) };
				pointers[place] = &extras[place];
			}
			std::vector<Extra*> old = pointers;
			std::stable_sort(old.begin(), old.end(), [](Extra* a, Extra* b)
			    { return b->z > a->z; });
			es_window_sort_extras(reinterpret_cast<void**>(pointers.data()), pointers.size(),
			    [](const void* item)
			    { return static_cast<const Extra*>(item)->z; });
			bool same = true;
			std::string oldOrder, newOrder;
			for (size_t place = 0; place < count; ++place)
			{
				same = same && old[place]->id == pointers[place]->id && old[place]->z == pointers[place]->z;
				oldOrder += std::to_string(old[place]->z) + ":" + std::to_string(old[place]->id) + " ";
				newOrder += std::to_string(pointers[place]->z) + ":" + std::to_string(pointers[place]->id) + " ";
			}
			check(same, "extras order " + oldOrder + " | " + newOrder);
		}
	}

	void messageHelpers()
	{
		const std::vector<std::string> pieces = { "", "a", "?", "YES", "OK", "NO", "OUI", "NON", " ", "\x01", "\xC3\xA9" };
		for (int i = 0; i < 4000; ++i)
		{
			const std::string message = randomText(pieces, 6);
			const std::string first = one(pieces);
			const std::string second = randomText(pieces, 2);
			const std::string yesLabel = one(pieces);
			const std::string okLabel = one(pieces);
			const bool hasChoice = yes();
			const EsMessageHints found = es_message_hints(view(message), view(first), view(yesLabel), view(okLabel), hasChoice);
			check(found.isQuestion == (message.find('?') != std::string::npos) && found.isYes == (first == yesLabel) &&
			          found.isOk == (first == okLabel) && found.hasChoice == hasChoice,
			    "message hints");

			const float letter = randomFloat();
			check(sameFloat(es_message_picture_size(letter), letter * 2.0f), "picture size");
			const int screen = below(8001);
			check(sameFloat(es_message_text_margin(screen), screen * 0.015f), "text margin");
		}
		for (int rtl = 0; rtl < 2; ++rtl)
			for (int small = 0; small < 2; ++small)
				for (int picture = 0; picture < 2; ++picture)
				{
					const EsMessageLayout layout = es_message_layout(picture != 0, small != 0, rtl != 0);
					const int pictureColumn = rtl ? 1 : 0;
					const int textColumn = (picture != 0 && !rtl) ? 1 : 0;
					const int textColumns = picture != 0 ? 1 : 2;
					int alignment = (picture == 0 || small != 0) ? 1 : (rtl ? 2 : 0);
					if (rtl)
						alignment = 2;
					check(layout.pictureColumn == pictureColumn && layout.textColumn == textColumn && layout.textColumns == textColumns &&
					          layout.textAlignment == alignment,
					    "message layout");
					check(es_message_picture_column(rtl != 0) == pictureColumn, "picture column");
				}

		const std::vector<std::string> labels = { "OK", "NO", "OUI", "NON", "", "ok", " MAYBE" };
		for (int i = 0; i < 4000; ++i)
		{
			const std::string label = one(labels);
			const std::string ok = one(labels);
			const std::string no = one(labels);
			const bool old = label == ok || label == no;
			check(es_message_is_refusing(view(label), view(ok), view(no)) == old, "refusing button");
		}
	}

	std::string oldToHex(unsigned int color)
	{
		char hex[10];
		hex[0] = 0;
		const auto len = snprintf(hex, sizeof(hex) - 1, "%08X", color);
		hex[len] = 0;
		return hex;
	}

	std::string oldJoin(const std::vector<std::string>& items, const std::string& separator)
	{
		std::string data;
		for (const auto& item : items)
		{
			if (!data.empty())
				data += separator;
			data += item;
		}
		return data;
	}

	std::string oldVectorToCommaString(Utils::String::stringVector items)
	{
		std::string string;
		std::sort(items.begin(), items.end());
		for (const auto& item : items)
			string += (string.length() ? "," : "") + item;
		return string;
	}

	std::vector<std::string> oldCommaSplit(const std::string& input)
	{
		std::vector<std::string> output;
		if (input.empty())
			return output;
		const char* src = input.c_str();
		while (true)
		{
			const char* divider = strchr(src, ',');
			const size_t length = divider ? divider - src : strlen(src);
			output.emplace_back(src, length);
			if (!divider)
				return output;
			src += length + 1;
		}
	}

	void stringHelpers()
	{
		const std::vector<std::string> pieces = { "", "a", "b", "ab", "A", ",", " ", "\0", std::string("\0", 1), "\xC3\xA9", "\xFF", "long piece" };
		for (int i = 0; i < 3000; ++i)
		{
			const unsigned int color = static_cast<unsigned int>(generator());
			check(Utils::String::toHexString(color) == oldToHex(color), "hex string");

			const size_t count = static_cast<size_t>(below(6));
			Utils::String::stringVector items;
			for (size_t place = 0; place < count; ++place)
				items.push_back(randomText(pieces, 3));
			const std::string separator = randomText(pieces, 2);
			check(Utils::String::join(items, separator) == oldJoin(items, separator), "join");
			check(Utils::String::vectorToCommaString(items) == oldVectorToCommaString(items), "vector to comma string");

			const std::string commas = randomText({ "", "a", ",", ",,", "\0", "\xC3\xA9", " " }, 7);
			check(Utils::String::commaStringToVector(commas) == oldCommaSplit(commas), "comma string to vector");
		}
	}

	void vectorHelpers()
	{
		for (int i = 0; i < 5000; ++i)
		{
			const float ax = randomFloat(), ay = randomFloat(), bx = randomFloat(), by = randomFloat();
			const float fraction = randomFloat() / 100.0f;
			Vector2f v2(ax, ay);
			v2.round();
			const float expectedX = static_cast<float>(static_cast<int>(ax + 0.5f));
			const float expectedY = static_cast<float>(static_cast<int>(ay + 0.5f));
			check(sameFloat(v2.x(), expectedX) && sameFloat(v2.y(), expectedY), "vector2 round");

			Vector2f start2(ax, ay), end2(bx, by), lerped2;
			lerped2.lerp(start2, end2, fraction);
			check(sameFloat(lerped2.x(), oldLerp(ax, bx, fraction)) && sameFloat(lerped2.y(), oldLerp(ay, by, fraction)), "vector2 lerp");

			const std::string firstText = std::to_string(ax);
			const std::string secondText = std::to_string(ay);
			const Vector2f parsed = Vector2f::parseString(firstText + " " + secondText);
			check(sameFloat(parsed.x(), Utils::String::toFloat(firstText)) && sameFloat(parsed.y(), Utils::String::toFloat(secondText)), "vector2 parse standard");
			const std::string mixed = randomText({ "", " ", "1", "-2.5", "x", "\0", "\xFF" }, 5);
			const size_t divider = mixed.find(' ');
			Vector2f expected;
			if (divider != std::string::npos)
				expected = Vector2f(Utils::String::toFloat(mixed.substr(0, divider)), Utils::String::toFloat(mixed.substr(divider)));
			else
				expected = Vector2f(Utils::String::toFloat(mixed), Utils::String::toFloat(mixed));
			const Vector2f got = Vector2f::parseString(mixed);
			check(sameFloat(got.x(), expected.x()) && sameFloat(got.y(), expected.y()), "vector2 parse");

			Vector2f formattedSource(ax, ay);
			check(formattedSource.toString() == std::to_string(ax) + " " + std::to_string(ay), "vector2 to string");

			Vector3f v3(ax, ay, bx);
			v3.round();
			check(sameFloat(v3.x(), expectedX) && sameFloat(v3.y(), expectedY) && sameFloat(v3.z(), static_cast<float>(static_cast<int>(bx + 0.5f))), "vector3 round");
			Vector3f start3(ax, ay, bx), end3(bx, by, ax), lerped3;
			lerped3.lerp(start3, end3, fraction);
			check(sameFloat(lerped3.x(), oldLerp(ax, bx, fraction)) && sameFloat(lerped3.y(), oldLerp(ay, by, fraction)) &&
			          sameFloat(lerped3.z(), oldLerp(bx, ax, fraction)),
			    "vector3 lerp");

			Vector4f v4(ax, ay, bx, by);
			v4.round();
			check(sameFloat(v4.x(), expectedX) && sameFloat(v4.y(), expectedY), "vector4 round");
			Vector4f start4(ax, ay, bx, by), end4(bx, by, ax, ay), lerped4;
			lerped4.lerp(start4, end4, fraction);
			check(sameFloat(lerped4.x(), oldLerp(ax, bx, fraction)) && sameFloat(lerped4.y(), oldLerp(ay, by, fraction)) &&
			          sameFloat(lerped4.z(), oldLerp(bx, ax, fraction)) && sameFloat(lerped4.w(), oldLerp(by, ay, fraction)),
			    "vector4 lerp");
			Vector4f scaled(ax, ay, bx, by);
			scaled *= Vector2f(0.5f, -2.0f);
			check(sameFloat(scaled.x(), ax * 0.5f) && sameFloat(scaled.y(), ay * -2.0f) && sameFloat(scaled.z(), bx * 0.5f) &&
			          sameFloat(scaled.w(), by * -2.0f),
			    "vector4 multiply");
		}

		const float specials[] = { 0.0f, -0.0f, 1.0f, -1.0f, std::numeric_limits<float>::infinity(),
			-std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() };
		for (float x : specials)
			for (float y : specials)
			{
				Vector2f value(x, y);
				check(value.toString() == std::to_string(x) + " " + std::to_string(y), "vector2 to string special");
			}
	}

	std::string oldFormatUuid(const uint8_t bytes[16])
	{
		std::stringstream ss;
		ss << std::hex << std::setfill('0');
		for (int i = 0; i < 16; ++i)
		{
			if (i == 4 || i == 6 || i == 8 || i == 10)
				ss << '-';
			int byte = bytes[i];
			if (i == 6)
				byte = (byte & 0x0F) | 0x40;
			if (i == 8)
				byte = (byte & 0x3F) | 0x80;
			ss << std::setw(2) << byte;
		}
		return ss.str();
	}

	void uuidHelpers()
	{
		const uint8_t fixed[][16] = {
			{},
			{ 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
			{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 },
		};
		for (const auto& bytes : fixed)
		{
			std::string formatted;
			es_core_format_uuid(bytes, &formatted, Utils::RustText::append);
			check(formatted == oldFormatUuid(bytes), "format uuid");
		}
		for (int i = 0; i < 2000; ++i)
		{
			uint8_t bytes[16];
			for (auto& byte : bytes)
				byte = static_cast<uint8_t>(generator());
			std::string formatted;
			es_core_format_uuid(bytes, &formatted, Utils::RustText::append);
			check(formatted == oldFormatUuid(bytes), "format uuid random");
		}
		std::set<std::string> seen;
		for (int i = 0; i < 200; ++i)
		{
			const std::string uuid = Randomizer::generateUUID();
			check(uuid.size() == 36 && uuid[8] == '-' && uuid[13] == '-' && uuid[18] == '-' && uuid[23] == '-' && uuid[14] == '4' &&
			          (uuid[19] == '8' || uuid[19] == '9' || uuid[19] == 'a' || uuid[19] == 'b'),
			    "generate uuid");
			for (size_t place = 0; place < uuid.size(); ++place)
				if (place != 8 && place != 13 && place != 18 && place != 23)
					check((uuid[place] >= '0' && uuid[place] <= '9') || (uuid[place] >= 'a' && uuid[place] <= 'f'), "uuid digits");
			seen.insert(uuid);
		}
		check(seen.size() > 190, "uuid uniqueness");
	}

	int oldSmallInteger(const Utils::Json::Value& value)
	{
		const int64_t number = value.integer();
		return std::in_range<int>(number) ? static_cast<int>(number) : 0;
	}

	int oldLooseInt(const Utils::Json::Value& value)
	{
		return value.isText() ? Utils::String::toInteger(value.text()) : oldSmallInteger(value);
	}

	std::string oldLooseText(const Utils::Json::Value& value)
	{
		return value.isInteger() ? std::to_string(value.integer()) : value.text();
	}

	void jsonHelpers()
	{
		Utils::Json::Document document;
		const std::string json = R"({"int":42,"neg":-7,"imax":2147483647,"imin":-2147483648,"big":2147483648,"small":-2147483649,)"
		                         R"("huge":9223372036854775807,"float":1.5,"text":"42","space":" 42","minus":"-42","bad":"12x",)"
		                         R"("empty":"","bool":true,"null":null,"arr":[1],"obj":{},"nul":"a\u0000b"})";
		std::string error;
		check(document.parse(json, error), "json parse");
		const char* keys[] = { "int", "neg", "imax", "imin", "big", "small", "huge", "float", "text", "space", "minus", "bad", "empty", "bool", "null", "arr", "obj", "nul" };
		for (const char* key : keys)
		{
			const Utils::Json::Value value = document.root()[key];
			check(Utils::Json::smallInteger(value) == oldSmallInteger(value), std::string("small integer ") + key);
			check(Utils::Json::looseInt(value) == oldLooseInt(value), std::string("loose int ") + key);
			check(Utils::Json::looseText(value) == oldLooseText(value), std::string("loose text ") + key);
		}
		const Utils::Json::Value missing;
		check(Utils::Json::smallInteger(missing) == 0 && Utils::Json::looseInt(missing) == 0 && Utils::Json::looseText(missing).empty(), "loose missing");
		const Utils::Json::Value absent = document.root()["absent"];
		check(Utils::Json::smallInteger(absent) == 0 && Utils::Json::looseInt(absent) == 0 && Utils::Json::looseText(absent).empty(), "loose absent");
	}

	void xmlHelpers()
	{
		const std::vector<std::string> pieces = { "", "1", "t", "T", "y", "Y", "0", "true", "yes", " ", "\0", "\xC3\xA9" };
		for (int i = 0; i < 2000; ++i)
		{
			const std::string value = randomText(pieces, 4);
			const bool old = !value.empty() && std::string("1tTyY").find(value.front()) != std::string::npos;
			check(es_core_xml_boolean(view(value)) == old, "xml boolean");
		}
		Utils::Xml::Document document;
		std::string error;
		check(document.parse("<a x=\"1\" y=\"true\" z=\"no\" w=\"\" q=\"Y\" n=\"0\"/>", error), "xml parse");
		const Utils::Xml::Node node = document.root().child("a");
		for (const char* name : { "x", "y", "z", "w", "q", "n", "missing" })
		{
			const std::string value = node.attribute(name);
			const bool old = !value.empty() && std::string("1tTyY").find(value.front()) != std::string::npos;
			check(node.booleanAttribute(name) == old, std::string("xml node boolean ") + name);
		}
	}

	void dosTimeHelpers()
	{
		for (int i = 0; i < 20000; ++i)
		{
			const uint16_t date = static_cast<uint16_t>(generator());
			const uint16_t time = static_cast<uint16_t>(generator());
			const EsDosTimeFields fields = es_core_dos_time_fields(date, time);
			check(fields.year == ((date >> 9) & 127) + 80 && fields.month == ((date >> 5) & 15) - 1 && fields.day == (date & 31) &&
			          fields.hour == ((time >> 11) & 31) && fields.minute == ((time >> 5) & 63) && fields.second == ((time << 1) & 62),
			    "dos time");
		}
	}

	void writeU16(std::string& out, uint16_t value)
	{
		out.push_back(static_cast<char>(value & 0xFF));
		out.push_back(static_cast<char>(value >> 8));
	}

	void writeU32(std::string& out, uint32_t value)
	{
		for (int shift = 0; shift < 32; shift += 8)
			out.push_back(static_cast<char>((value >> shift) & 0xFF));
	}

	void writeStoredZip(const std::filesystem::path& path, const std::vector<std::pair<std::string, std::string>>& files)
	{
		std::string data;
		std::string directory;
		for (const auto& [name, content] : files)
		{
			const uint32_t offset = static_cast<uint32_t>(data.size());
			const uint32_t crc = Utils::Zip::ZipFile::computeCRC(0, content.data(), content.size());
			const uint16_t date = (44 << 9) | (2 << 5) | 29;
			const uint16_t time = (12 << 11) | (34 << 5) | 28;
			std::string header;
			writeU32(header, 0x04034b50);
			writeU16(header, 20);
			writeU16(header, 0);
			writeU16(header, 0);
			writeU16(header, time);
			writeU16(header, date);
			writeU32(header, crc);
			writeU32(header, static_cast<uint32_t>(content.size()));
			writeU32(header, static_cast<uint32_t>(content.size()));
			writeU16(header, static_cast<uint16_t>(name.size()));
			writeU16(header, 0);
			data += header + name + content;

			std::string entry;
			writeU32(entry, 0x02014b50);
			writeU16(entry, 20);
			writeU16(entry, 20);
			writeU16(entry, 0);
			writeU16(entry, 0);
			writeU16(entry, time);
			writeU16(entry, date);
			writeU32(entry, crc);
			writeU32(entry, static_cast<uint32_t>(content.size()));
			writeU32(entry, static_cast<uint32_t>(content.size()));
			writeU16(entry, static_cast<uint16_t>(name.size()));
			writeU16(entry, 0);
			writeU16(entry, 0);
			writeU16(entry, 0);
			writeU16(entry, 0);
			writeU32(entry, 0);
			writeU32(entry, offset);
			directory += entry + name;
		}
		const uint32_t directoryOffset = static_cast<uint32_t>(data.size());
		data += directory;
		writeU32(data, 0x06054b50);
		writeU16(data, 0);
		writeU16(data, 0);
		writeU16(data, static_cast<uint16_t>(files.size()));
		writeU16(data, static_cast<uint16_t>(files.size()));
		writeU32(data, static_cast<uint32_t>(directory.size()));
		writeU32(data, directoryOffset);
		writeU16(data, 0);
		std::ofstream file(path, std::ios::binary);
		file.write(data.data(), static_cast<std::streamsize>(data.size()));
	}

	struct TempFolder
	{
		std::filesystem::path path;
		TempFolder()
		{
			path = std::filesystem::temp_directory_path() / ("es-core-window-helpers-" + std::to_string(getpid()));
			std::filesystem::remove_all(path);
			std::filesystem::create_directories(path);
		}
		~TempFolder()
		{
			std::filesystem::remove_all(path);
		}
	};

	void zipHelpers()
	{
		TempFolder folder;
		const std::filesystem::path archive = folder.path / "test.zip";
		const std::vector<std::pair<std::string, std::string>> files = {
			{ "b.txt", "bravo" },
			{ "a.txt", "alpha" },
		};
		writeStoredZip(archive, files);
		Utils::Zip::ZipFile zip;
		check(zip.load(archive.string()), "zip load");
		const std::string expectedCrc = oldToHex(Utils::Zip::ZipFile::computeCRC(0, "alpha", 5));
		check(zip.getFileCrc("a.txt") == expectedCrc, "zip crc hex");
		std::vector<std::string> names = { "a.txt", "b.txt" };
		std::sort(names.begin(), names.end());
		MD5 md5;
		for (const auto& name : names)
		{
			const std::string content = name == "a.txt" ? "alpha" : "bravo";
			md5.update(content.data(), content.size());
		}
		md5.finalize();
		check(zip.getAllFilesMd5() == md5.hexdigest(), "zip md5 sorted");

		const std::filesystem::path output = folder.path / "a.txt";
		check(zip.extract("a.txt", output.string(), true), "zip extract");
		std::ifstream extracted(output, std::ios::binary);
		const std::string content((std::istreambuf_iterator<char>(extracted)), std::istreambuf_iterator<char>());
		check(content == "alpha", "zip content");
		struct tm expectedTime{};
		expectedTime.tm_isdst = -1;
		expectedTime.tm_year = 44 + 80;
		expectedTime.tm_mon = 2 - 1;
		expectedTime.tm_mday = 29;
		expectedTime.tm_hour = 12;
		expectedTime.tm_min = 34;
		expectedTime.tm_sec = 56;
		struct stat info{};
		check(stat(output.c_str(), &info) == 0 && info.st_mtime == mktime(&expectedTime), "zip time");
	}
}   // namespace

int main()
{
	windowHelpers();
	messageHelpers();
	stringHelpers();
	vectorHelpers();
	uuidHelpers();
	jsonHelpers();
	xmlHelpers();
	dosTimeHelpers();
	zipHelpers();
	if (failures == 0)
		std::printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
