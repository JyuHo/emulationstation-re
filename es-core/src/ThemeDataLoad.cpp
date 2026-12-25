// Theme loading.
//
// The files are read in Rust (rust/es-utils/src/theme.rs), that keeps the state of the theme: variables,
// choices, views. ThemeTree makes the views that the components use from it, when they are needed.

#include "ThemeData.h"

#include "Settings.h"
#include "SystemConf.h"
#include "ThemeHost.h"
#include "ThemeTree.h"
#include "es_rust_theme.h"
#include "utils/RustText.h"

using Utils::RustText::text;
using Utils::RustText::view;

std::shared_ptr<ThemeData::ThemeMenu> ThemeData::mMenuTheme;
ThemeData* ThemeData::mDefaultTheme = nullptr;

namespace
{
	// The value of a setting for the themes, or nothing if it has no value
	void addSetting(const std::string& name, std::map<std::string, std::string>& variables)
	{
		Settings* settings = Settings::getInstance();
		std::string& value = variables["settings." + name];

		switch (settings->getSettingType(name))
		{
		case SettingType::String:
			value = settings->getString(name);
			break;
		case SettingType::Bool:
			value = settings->getBool(name) ? "true" : "false";
			break;
		case SettingType::Int:
			value = std::to_string(settings->getInt(name));
			break;
		case SettingType::Float:
			value = std::to_string(settings->getFloat(name));
			break;
		default:
			variables.erase("settings." + name);
			break;
		}
	}
}   // namespace

void ThemeData::CloseTheme::operator()(EsTheme* theme) const
{
	es_theme_close(theme);
}

ThemeData::ThemeData(bool temporary)
{
	if (temporary)
		mTheme.reset(es_theme_new(nullptr, {}));
	else
		mTheme.reset(es_theme_new(ThemeHost().get(), view(SystemConf::getInstance()->get("system.language"))));
}

void ThemeData::loadFile(const std::string& system, const std::map<std::string, std::string>& sysDataMap, const std::string& path, bool fromFile)
{
	std::map<std::string, std::string> variables = sysDataMap;
	for (const auto& name : Settings::getInstance()->getSettingsNames())
		if (name.find('.') == std::string::npos)
			addSetting(name, variables);

	std::vector<EsThemeVariable> items;
	items.reserve(variables.size());
	for (const auto& [name, value] : variables)
		items.push_back({ view(name), view(value) });

	std::string error;
	const bool isLoaded = es_theme_load(mTheme.get(), ThemeHost().get(), view(system), { items.data(), items.size() }, view(path), fromFile, &error, Utils::RustText::append);
	update();
	if (!isLoaded)
		throw ThemeException(error);

	if (system != "splash" && system != "imageviewer" && system != "default")
	{
		mMenuTheme = nullptr;
		mDefaultTheme = this;
	}
}

void ThemeData::update()
{
	std::lock_guard<std::mutex> lock(mViewsMutex);
	mViews.clear();
	mSubsets = ThemeTree::readSubsets(mTheme.get());
}

std::shared_ptr<ThemeData> ThemeData::clone(const std::string& viewName)
{
	auto theme = std::make_shared<ThemeData>(true);
	theme->mTheme.reset(es_theme_copy(mTheme.get(), view(viewName)));
	theme->mSubsets = mSubsets;
	return theme;
}

bool ThemeData::appendFile(const std::string& path, bool perGameOverride)
{
	const bool isRead = es_theme_append(mTheme.get(), ThemeHost().get(), view(path), perGameOverride);
	update();
	return isRead;
}

std::string ThemeData::getSystemThemeFolder() const
{
	return text(es_theme_info(mTheme.get()).system);
}

std::string ThemeData::getDefaultView() const
{
	return text(es_theme_info(mTheme.get()).defaultView);
}

std::string ThemeData::getDefaultTransition() const
{
	return text(es_theme_info(mTheme.get()).defaultTransition);
}

std::string ThemeData::getVariable(const std::string& name) const
{
	return text(es_theme_variable(mTheme.get(), view(name)));
}
