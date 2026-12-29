#pragma once

// What BatteryIconComponent, BatteryTextComponent and NetworkIconComponent did before their logic was written in
// Rust, for the parity test.

#include "es_rust_window.h"
#include "utils/RustText.h"

#include <functional>
#include <string>

namespace OldStatusIcons
{
	struct BatteryInfo
	{
		bool hasBattery = false;
		int level = 0;
		bool isCharging = false;
	};

	struct BatteryIcon
	{
		BatteryInfo info;
		bool dirty = true;
		bool visible = true;
		std::string paths[6];

		struct Update
		{
			bool updated = false;
			bool visible = false;
			bool setsPicture = false;
			std::string picture;
		};

		void setBattery(BatteryInfo value)
		{
			info = value;
			dirty = true;
		}

		void setPath(int index, const std::string& path)
		{
			if (index >= 0 && index < 6)
				paths[index] = path;
		}

		Update update(const std::string& showBattery, const std::function<BatteryInfo()>& query)
		{
			Update result;
			if (!dirty)
				return result;
			result.updated = true;
			if (showBattery.empty())
				info.hasBattery = false;
			else
				info = query();

			visible = info.hasBattery;
			result.visible = visible;
			if (info.hasBattery)
			{
				result.setsPicture = true;
				const EsText pictures[] = {
					Utils::RustText::view(paths[0]),
					Utils::RustText::view(paths[1]),
					Utils::RustText::view(paths[2]),
					Utils::RustText::view(paths[3]),
					Utils::RustText::view(paths[4]),
					Utils::RustText::view(paths[5]),
				};
				result.picture = Utils::RustText::text(es_battery_picture(info.level, info.isCharging, pictures));
			}
			dirty = false;
			return result;
		}
	};

	struct BatteryText
	{
		BatteryInfo info;
		bool dirty = true;
		bool visible = true;

		struct Update
		{
			bool updated = false;
			bool visible = false;
			std::string text;
		};

		void setBattery(BatteryInfo value)
		{
			info = value;
			dirty = true;
		}

		Update update(const std::string& showBattery, const std::function<BatteryInfo()>& query)
		{
			Update result;
			if (!dirty)
				return result;
			result.updated = true;
			if (showBattery != "text")
				info.hasBattery = false;
			else
				info = query();

			visible = info.hasBattery && info.level >= 0;
			result.visible = visible;
			result.text = std::to_string(info.level) + "%";
			dirty = false;
			return result;
		}
	};

	struct NetworkIcon
	{
		bool connected = false;
		bool planeMode = false;
		bool dirty = true;
		bool visible = false;
		std::string networkIcon;
		std::string planemodeIcon;

		struct Update
		{
			bool updated = false;
			bool visible = false;
			bool setsPicture = false;
			std::string picture;
		};

		void setState(bool isConnected, bool isPlaneMode)
		{
			connected = isConnected;
			planeMode = isPlaneMode;
			dirty = true;
		}

		Update update(bool showNetwork)
		{
			Update result;
			if (!dirty)
				return result;
			result.updated = true;
			const bool networkConnected = showNetwork && connected;
			const bool planemodeEnabled = showNetwork && planeMode;
			visible = networkConnected || planemodeEnabled;
			result.visible = visible;
			if (visible)
			{
				result.setsPicture = true;
				result.picture = networkIcon;
				if (planemodeEnabled && !planemodeIcon.empty())
					result.picture = planemodeIcon;
			}
			dirty = false;
			return result;
		}
	};
}   // namespace OldStatusIcons
