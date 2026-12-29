#include "guis/GuiMenuInternal.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <fstream>
#include <iterator>

// Saves and restores <config>/themesettings/<theme>.cfg, with what the user chose for a theme. What is in this file
// is decided in Rust: rust/es-utils/src/theme_files.rs.

void GuiMenuPages::saveSubsetSettings()
{
	auto currentSystem = ViewController::get()->getState().getSystem();
	if (currentSystem == nullptr || currentSystem->getTheme() == nullptr)
		return;

	const auto subsets = currentSystem->getTheme()->getSubSetNames();
	std::vector<EsText> choices;
	for (const auto& subset : subsets)
		choices.push_back(Utils::RustText::view(subset));

	std::vector<std::string> names;   // of the systems, then of their themes
	for (auto system : SystemData::sSystemVector)
		names.push_back(system->getName());
	for (auto system : SystemData::sSystemVector)
		names.push_back(system->getThemeFolder());

	std::vector<EsText> views;
	for (const auto& name : names)
		views.push_back(Utils::RustText::view(name));
	const size_t count = SystemData::sSystemVector.size();
	const EsTexts chosen = { choices.data(), choices.size() };
	const EsTexts systems = { views.data(), count };
	const EsTexts themeFolders = { views.data() + count, count };

	const auto get = [](EsText name, void* out, EsAppend append)
	{
		const std::string value = Settings::getInstance()->getString(Utils::RustText::text(name));
		append(out, Utils::RustText::view(value).data, value.size());
	};
	std::string fileData;
	es_theme_file_write(&chosen, &systems, &themeFolders, get, &fileData, Utils::RustText::append);

	std::string path = Paths::getConfigPath() + "/themesettings";
	if (!Utils::FileSystem::exists(path))
		Utils::FileSystem::createDirectory(path);

	std::string themeSet = Settings::getInstance()->getString("ThemeSet");
	std::string fileName = path + "/" + themeSet + ".cfg";

	if (fileData.empty())
	{
		if (Utils::FileSystem::exists(fileName))
			Utils::FileSystem::removeFile(fileName);
	}
	else
		Utils::FileSystem::writeAllText(fileName, fileData);
}

void GuiMenuPages::loadSubsetSettings(const std::string& themeName)
{
	std::string path = Paths::getConfigPath() + "/themesettings";
	if (!Utils::FileSystem::exists(path))
		Utils::FileSystem::createDirectory(path);

	std::string fileName = path + "/" + themeName + ".cfg";
	if (!Utils::FileSystem::exists(fileName))
		return;

	std::ifstream systemConf(fileName);
	if (systemConf && systemConf.is_open())
	{
		const std::string content{ std::istreambuf_iterator<char>(systemConf), std::istreambuf_iterator<char>() };
		systemConf.close();

		const auto set = [](void*, EsText name, EsText value)
		{ Settings::getInstance()->setString(Utils::RustText::text(name), Utils::RustText::text(value)); };
		es_theme_file_read(Utils::RustText::view(content), nullptr, set);

		for (auto system : SystemData::sSystemVector)
		{
			auto defaultView = Settings::getInstance()->getString(system->getName() + ".defaultView");
			auto gridSizeOverride = Vector2f::parseString(Settings::getInstance()->getString(system->getName() + ".gridSize"));
			system->setSystemViewMode(defaultView, gridSizeOverride, false);
		}
	}
	else
		LOG(LogError) << "Unable to open " << fileName;
}
