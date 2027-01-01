// The host that gives the extensions of a system to the content file rule of Rust.
#include "FileDataContentHost.h"

#include "SystemData.h"
#include "es_rust_app_custom_filters.h"
#include "utils/RustText.h"

bool fileHasContentFiles(const std::string& path, bool isSource, const SystemEnvironmentData* environment)
{
	if (environment == nullptr)
		return false;

	std::vector<EsText> extensions;
	for (const std::string& extension : environment->mSearchExtensions)
		extensions.push_back(Utils::RustText::view(extension));
	return es_file_has_content_files(Utils::RustText::view(path), isSource, { extensions.data(), extensions.size() });
}
