// Writing of one FileData as an XML node: a node whose only metadata is the default name is
// dropped, and the path is written relative to the system unless full paths were asked for.
#include "Gamelist.h"
#include "GamelistInternal.h"

#include "FileData.h"
#include "FileFilterIndex.h"
#include "Genres.h"
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <map>
#include <set>
#include <stack>
#include <string>
#include <unordered_map>
#include <vector>

bool addFileDataNode(Utils::Xml::Node& parent, FileData* file, const char* tag, SystemData* system, bool fullPaths)
{
	// create game and add to parent node
	Utils::Xml::Node newNode = parent.appendChild(tag);

	// write metadata
	file->getMetadata().appendToXML(newNode, true, system->getStartPath(), fullPaths);

	// Only the default name: no other metadata worth keeping.
	Utils::Xml::Node first = newNode.firstChild();
	if (first && first.name() == "name" && !first.next() && first.text() == file->getDisplayName())
	{
		// if the only info is the default name, don't bother with this node
		// delete it and ultimately do nothing
		newNode.remove();
		return false;
	}

	if (fullPaths)
		newNode.prependChild("path").setText(file->getPath());
	else
	{
		// there's something useful in there so we'll keep the node, add the path
		// try and make the path relative if we can so things still work if we change the rom folder location in the future
		std::string path = Utils::FileSystem::createRelativePath(file->getPath(), system->getStartPath(), false);
		if (path.empty() && file->getType() == FOLDER)
			path = ".";

		newNode.prependChild("path").setText(path);
	}
	return true;
}

bool saveToXml(FileData* file, const std::string& fileName, bool fullPaths)
{
	SystemData* system = file->getSourceFileData()->getSystem();
	if (system == nullptr)
		return false;

	Utils::Xml::Document doc;
	Utils::Xml::Node root = doc.root().appendChild("gameList");

	const char* tag = file->getType() == GAME ? "game" : "folder";

	root.addAttribute("parentHash", std::to_string(system->getGamelistHash()));

	if (addFileDataNode(root, file, tag, system, fullPaths))
	{
		std::string folder = Utils::FileSystem::getParent(fileName);
		if (!Utils::FileSystem::exists(folder))
			Utils::FileSystem::createDirectory(folder);

		if (!doc.save(fileName, true))
		{
			LOG(LogError) << "Error saving metadata to \"" << fileName << "\" (for system " << system->getName() << ")!";
			return false;
		}

		return true;
	}

	return false;
}
