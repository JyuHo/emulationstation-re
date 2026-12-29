// The Linux backend of the motion sensors: the controllers are opened through evdev for their buttons, while
// their HID reports are read here through hidraw so the gyroscope and the accelerometer work at the same time.
#include "ControllerMotionInternal.h"

#ifdef __linux__

#include "Log.h"
#include "es_rust_motion.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>

namespace
{
	namespace fs = std::filesystem;

	bool readHex(const fs::path& file, uint16_t& value)
	{
		std::ifstream input(file);
		std::string text;
		if (!(input >> text))
			return false;

		char* end = nullptr;
		const unsigned long parsed = std::strtoul(text.c_str(), &end, 16);
		if (end == text.c_str() || parsed > 0xFFFFUL)
			return false;

		value = static_cast<uint16_t>(parsed);
		return true;
	}

	fs::path hidrawNode(const fs::path& hidDir)
	{
		std::error_code error;
		fs::directory_iterator entries(hidDir / "hidraw", error);
		if (error)
			return {};

		for (const fs::directory_entry& entry : entries)
		{
			const std::string name = entry.path().filename().string();
			if (name.rfind("hidraw", 0) == 0)
				return fs::path("/dev") / name;
		}
		return {};
	}
}   // namespace

bool openLinuxMotionSource(MotionSource& source)
{
	const fs::path eventPath(source.path);
	if (eventPath.parent_path() != "/dev/input")
		return false;

	std::error_code error;
	const fs::path device = fs::canonical(fs::path("/sys/class/input") / eventPath.filename() / "device", error);
	if (error)
		return false;

	const fs::path hidDir = device.parent_path().parent_path();
	if (!readHex(hidDir / "id/vendor", source.vendor) || !readHex(hidDir / "id/product", source.product))
		return false;

	if (es_motion_sensor_kind(source.vendor, source.product) == EsMotionSensorKind::None)
		return false;

	const fs::path node = hidrawNode(hidDir);
	if (node.empty())
		return false;

	const int fd = open(node.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0)
	{
		LOG(LogWarning) << "ControllerMotion: cannot open " << node.string() << " for " << source.name << ": " << std::strerror(errno);
		return false;
	}

	source.kind = MotionSourceKind::LinuxHidraw;
	source.hidFd = fd;
	return true;
}

bool readLinuxMotionSource(MotionSource& source)
{
	if (source.kind != MotionSourceKind::LinuxHidraw || source.hidFd < 0)
		return false;

	bool fresh = false;
	for (;;)
	{
		uint8_t buffer[128];
		const ssize_t length = read(source.hidFd, buffer, sizeof(buffer));
		if (length < 0)
		{
			if (errno == EINTR)
				continue;
			break;
		}
		if (length == 0)
			break;

		EsMotionSample sample{};
		if (es_motion_parse_report(source.vendor, source.product, buffer, static_cast<size_t>(length), &sample))
		{
			source.sample = sample;
			source.hasSample = true;
			fresh = true;
		}
	}
	return fresh;
}

#else

bool openLinuxMotionSource(MotionSource&)
{
	return false;
}

bool readLinuxMotionSource(MotionSource&)
{
	return false;
}

#endif
