#include "catalog/CatalogInstallerUtils.h"

#include "Log.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

namespace CatalogInstallerUtils
{
	static void giveLine(void* onLine, const uint8_t* data, size_t length) noexcept
	{
		const std::string line = Utils::String::trim(Utils::RustText::text({ data, length }));
		if (line.empty())
			return;

		LOG(LogDebug) << "Catalog: " << line;
		const auto& function = *static_cast<const std::function<void(const std::string&)>*>(onLine);
		if (function)
			function(line);
	}

	int run(const std::vector<std::string>& argv, const std::function<void(const std::string&)>& onLine)
	{
		LOG(LogInfo) << "Catalog: running " << Utils::String::join(argv, " ");

		std::vector<EsText> arguments;
		for (const std::string& arg : argv)
			arguments.push_back(Utils::RustText::view(arg));
		auto function = onLine;
		return es_program_run({ arguments.data(), arguments.size() }, true, &function, giveLine);
	}

	bool findInPath(const std::string& binary)
	{
		return es_program_exists(Utils::RustText::view(binary));
	}
}   // namespace CatalogInstallerUtils
