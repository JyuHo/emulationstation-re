#include "versus/VersusGamesFiles.h"

#include "Log.h"
#include "es_rust_versus_app.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

using Utils::RustText::view;

std::vector<std::shared_ptr<const Versus>> readVersusDefinitions(const std::string& folder)
{
	std::vector<std::shared_ptr<const Versus>> list;
	const auto content = Utils::FileSystem::getDirContent(folder);
	std::vector<EsText> paths;
	paths.reserve(content.size());
	for (const std::string& file : content)
		paths.push_back(view(file));

	std::vector<std::string> files;
	es_versus_definition_files(paths.data(), paths.size(), &files, Utils::RustText::addItem);
	for (const std::string& file : files)
	{
		std::string error;
		if (auto versus = Versus::read(Utils::FileSystem::readAllText(file), error))
			list.push_back(std::move(versus));
		else
			LOG(LogWarning) << "Versus: " << file << ": " << error;
	}
	return list;
}
