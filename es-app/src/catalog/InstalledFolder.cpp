#include "catalog/EmulatorCatalog.h"

namespace catalog
{
	void Installed::moveTo(const std::string& folder)
	{
		for (auto& [id, item] : emulators)
		{
			const std::string path = folder + "/" + id;
			if (item.path.empty() || item.path == path)
				continue;
			for (std::string& part : item.command)
				if (part.starts_with(item.path + "/"))
					part.replace(0, item.path.size(), path);
			item.path = path;
		}
	}
}   // namespace catalog
