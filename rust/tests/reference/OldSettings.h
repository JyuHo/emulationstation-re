#pragma once
#ifndef ES_REFERENCE_OLD_SETTINGS_H
#define ES_REFERENCE_OLD_SETTINGS_H

// The C++ code that es-utils/src/settings.rs and setting_values.rs replaced.

#include <map>
#include <pugixml/src/pugixml.hpp>
#include <set>
#include <string>
#include <vector>

namespace old_settings
{
	class Settings
	{
	  public:
		explicit Settings(unsigned long long memory);

		std::map<std::string, bool> mBoolMap;
		std::map<std::string, int> mIntMap;
		std::map<std::string, float> mFloatMap;
		std::map<std::string, std::string> mStringMap;
		bool mWasChanged = false;
		std::vector<std::string> changedNames;

		template <typename V>
		bool set(std::map<std::string, V>& map, const std::string& name, const V& value)
		{
			if (map.count(name) != 0 && map[name] == value)
				return false;
			map[name] = value;
			if (UNSAVED.count(name) == 0)
				mWasChanged = true;
			changedNames.push_back(name);
			return true;
		}

		bool setString(const std::string& name, const std::string& value)
		{
			return (!value.empty() || mStringMap.count(name) != 0) && set(mStringMap, name, value);
		}

		bool loadFile(const std::string& path)
		{
			pugi::xml_document doc;
			if (!doc.load_file(path.c_str()))
				return false;

			pugi::xml_node root = doc;
			if (doc.child("config"))
				root = doc.child("config");

			for (pugi::xml_node node : root.children("bool"))
				set(mBoolMap, node.attribute("name").as_string(), node.attribute("value").as_bool());
			for (pugi::xml_node node : root.children("int"))
				set(mIntMap, node.attribute("name").as_string(), node.attribute("value").as_int());
			for (pugi::xml_node node : root.children("float"))
				set(mFloatMap, node.attribute("name").as_string(), node.attribute("value").as_float());
			for (pugi::xml_node node : root.children("string"))
				setString(node.attribute("name").as_string(), node.attribute("value").as_string());

			auto it = mBoolMap.find("UseCustomCollectionsSystem");
			if (it != mBoolMap.cend())
			{
				if (!it->second)
					mStringMap["UseCustomCollectionsSystemEx"] = "false";
				mBoolMap.erase(it);
			}
			mWasChanged = false;
			return true;
		}

		bool saveFile(const std::string& path)
		{
			if (!mWasChanged)
				return false;
			mWasChanged = false;

			pugi::xml_document doc;
			pugi::xml_node config = doc.append_child("config");
			saveMap(config, mBoolMap, mDefaultBoolMap, "bool");
			saveMap(config, mIntMap, mDefaultIntMap, "int");
			saveMap(config, mFloatMap, mDefaultFloatMap, "float");
			for (const auto& [name, value] : mStringMap)
			{
				const auto def = mDefaultStringMap.find(name);
				if (UNSAVED.count(name) == 0 && value != (def != mDefaultStringMap.cend() ? def->second : ""))
					append(config, "string", name).set_value(value.c_str());
			}
			doc.save_file(path.c_str());
			return true;
		}

		std::vector<std::string> names() const
		{
			std::vector<std::string> result;
			for (const auto& item : mStringMap)
				result.push_back(item.first);
			for (const auto& item : mBoolMap)
				result.push_back(item.first);
			for (const auto& item : mIntMap)
				result.push_back(item.first);
			for (const auto& item : mFloatMap)
				result.push_back(item.first);
			return result;
		}

	  private:
		inline static const std::set<std::string> UNSAVED = {
			"Debug",
			"DebugText",
			"DebugImage",
			"DebugGrid",
			"DebugMouse",
			"ForceKid",
			"ForceKiosk",
			"IgnoreGamelist",
			"HideConsole",
			"ShowExit",
			"ExitOnRebootRequired",
			"AlternateSplashScreen",
			"SplashScreen",
			"SplashScreenProgress",
			"FullscreenBorderless",
			"Windowed",
			"WindowWidth",
			"WindowHeight",
			"ScreenWidth",
			"ScreenHeight",
			"ScreenOffsetX",
			"ScreenOffsetY",
			"ScreenRotate",
			"MonitorID",
			"PackGamelists",
			"BuildMultiDiskContentCache",
		};

		std::map<std::string, bool> mDefaultBoolMap;
		std::map<std::string, int> mDefaultIntMap;
		std::map<std::string, float> mDefaultFloatMap;
		std::map<std::string, std::string> mDefaultStringMap;

		static pugi::xml_attribute append(pugi::xml_node config, const char* type, const std::string& name)
		{
			pugi::xml_node node = config.append_child(type);
			node.append_attribute("name").set_value(name.c_str());
			return node.append_attribute("value");
		}

		template <typename V>
		static void saveMap(pugi::xml_node config, const std::map<std::string, V>& map, const std::map<std::string, V>& defaults, const char* type)
		{
			for (const auto& [name, value] : map)
			{
				const auto def = defaults.find(name);
				if (UNSAVED.count(name) == 0 && value != (def != defaults.cend() ? def->second : V()))
					append(config, type, name).set_value(value);
			}
		}
	};
}   // namespace old_settings

#endif   // ES_REFERENCE_OLD_SETTINGS_H
