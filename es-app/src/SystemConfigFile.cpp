// Reading of the system files. Their merging is in SystemConfigMerge.cpp.
#include "SystemConfigFile.h"

#include "Log.h"
#include "utils/FileSystemUtil.h"

using Utils::Xml::Node;

namespace SystemConfigFile
{
	Node read(Utils::Xml::Document& document, const std::string& path)
	{
		const std::string name = Utils::FileSystem::getFileName(path);
		std::string error;
		if (!document.read(path, error))
		{
			LOG(LogError) << "Could not parse " << name << " file!";
			LOG(LogError) << error;
			return {};
		}

		Node systems = document.root().child("systemList");
		if (!systems)
			LOG(LogError) << name << " is missing the <systemList> tag!";

		return systems;
	}
}   // namespace SystemConfigFile
