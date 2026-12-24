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
#include "utils/XmlFile.h"

#include <pugixml/src/pugixml.hpp>

#include <algorithm>
#include <map>
#include <set>
#include <stack>
#include <string>
#include <unordered_map>
#include <vector>

bool addFileDataNode(pugi::xml_node& parent, FileData* file, const char* tag, SystemData* system, bool fullPaths)
{
	// create game and add to parent node
	pugi::xml_node newNode = parent.append_child(tag);

	// write metadata
	file->getMetadata().appendToXML(newNode, true, system->getStartPath(), fullPaths);

	auto children = newNode.children();
	auto first = children.begin();
	auto second = first;
	if (first != children.end())
		++second;

	// Only the default name: no other metadata worth keeping.
	if (first != children.end() && std::string(first->name()) == "name" && second == children.end() &&
	    newNode.child("name").text().get() == file->getDisplayName())
	{
		// if the only info is the default name, don't bother with this node
		// delete it and ultimately do nothing
		parent.remove_child(newNode);
		return false;
	}

	if (fullPaths)
		newNode.prepend_child("path").text().set(file->getPath().c_str());
	else
	{
		// there's something useful in there so we'll keep the node, add the path
		// try and make the path relative if we can so things still work if we change the rom folder location in the future
		std::string path = Utils::FileSystem::createRelativePath(file->getPath(), system->getStartPath(), false).c_str();
		if (path.empty() && file->getType() == FOLDER)
			path = ".";

		newNode.prepend_child("path").text().set(path.c_str());
	}
	return true;
}

bool saveToXml(FileData* file, const std::string& fileName, bool fullPaths)
{
	SystemData* system = file->getSourceFileData()->getSystem();
	if (system == nullptr)
		return false;

	pugi::xml_document doc;
	pugi::xml_node root = doc.append_child("gameList");

	const char* tag = file->getType() == GAME ? "game" : "folder";

	root.append_attribute("parentHash").set_value(system->getGamelistHash());

	if (addFileDataNode(root, file, tag, system, fullPaths))
	{
		std::string folder = Utils::FileSystem::getParent(fileName);
		if (!Utils::FileSystem::exists(folder))
			Utils::FileSystem::createDirectory(folder);

		if (!Utils::FileSystem::replaceXml(fileName, doc, Utils::FileSystem::FileKind::Temporary))
		{
			LOG(LogError) << "Error saving metadata to \"" << fileName << "\" (for system " << system->getName() << ")!";
			return false;
		}

		return true;
	}

	return false;
}
