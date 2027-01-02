#include "catalog/CatalogInstallerUtils.h"

#include "es_rust.h"
#include "utils/RustText.h"

namespace CatalogInstallerUtils
{
	std::string coreFile(const std::string& id)
	{
		std::string file;
		es_core_library(Utils::RustText::view(id), &file, Utils::RustText::append);
		return file;
	}
}   // namespace CatalogInstallerUtils
