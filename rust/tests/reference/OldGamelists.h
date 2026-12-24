#pragma once
#ifndef ES_TESTS_OLD_GAMELISTS_H
#define ES_TESTS_OLD_GAMELISTS_H

// The C++ code that es-utils/src/gamelist.rs replaced, from GamelistNode.cpp, GamelistMedia.cpp, GamelistRecovery.cpp,
// GamelistMaintenance.cpp and GamelistCleanup.cpp. The files to remove are only listed

#include "MetaData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/XmlDocument.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace OldGamelists
{
	enum FileType
	{
		GAME,
		FOLDER
	};

	struct FileData
	{
		MetaDataList fields{ GAME_METADATA };
		std::string path;
		std::string name;
		FileType type = GAME;

		const MetaDataList& getMetadata() const { return fields; }
		const std::string& getPath() const { return path; }
		const std::string& getDisplayName() const { return name; }
		FileType getType() const { return type; }
	};

	struct SystemData
	{
		std::string folder;

		const std::string& getStartPath() const { return folder; }
	};

	inline bool addFileDataNode(Utils::Xml::Node& parent, FileData* file, const char* tag, SystemData* system, bool fullPaths = false)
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

	inline bool resolveMissingMedia(Utils::Xml::Node fileNode, Utils::Xml::Node mddPath, const MetaDataDecl& mdd,
	    FileData* file, SystemData* system, const std::string& gamePath, std::set<std::string>& knownMedias)
	{
		std::string ext = ".jpg";
		std::string folder = "/images/";
		std::string suffix;

		switch (mdd.id)
		{
		case MetaDataId::Image:
			suffix = "image";
			break;
		case MetaDataId::Thumbnail:
			suffix = "thumb";
			break;
		case MetaDataId::Marquee:
			suffix = "marquee";
			break;
		case MetaDataId::Video:
			suffix = "video";
			folder = "/videos/";
			ext = ".mp4";
			break;
		case MetaDataId::FanArt:
			suffix = "fanart";
			break;
		case MetaDataId::BoxBack:
			suffix = "boxback";
			break;
		case MetaDataId::BoxArt:
			suffix = "box";
			break;
		case MetaDataId::Wheel:
			suffix = "wheel";
			break;
		case MetaDataId::TitleShot:
			suffix = "titleshot";
			break;
		case MetaDataId::Manual:
			suffix = "manual";
			folder = "/manuals/";
			ext = ".pdf";
			break;
		case MetaDataId::Magazine:
			suffix = "magazine";
			folder = "/magazines/";
			ext = ".pdf";
			break;
		case MetaDataId::Map:
			suffix = "map";
			break;
		case MetaDataId::Cartridge:
			suffix = "cartridge";
			break;
		default:
			break;
		}

		if (!suffix.empty())
		{
			std::string mediaPath = system->getStartPath() + folder + file->getDisplayName() + "-" + suffix + ext;

			if (ext == ".pdf" && !Utils::FileSystem::exists(mediaPath))
			{
				mediaPath = system->getStartPath() + folder + file->getDisplayName() + ".pdf";
				if (!Utils::FileSystem::exists(mediaPath))
					mediaPath = system->getStartPath() + folder + file->getDisplayName() + ".cbz";
			}
			else if (ext != ".jpg" && !Utils::FileSystem::exists(mediaPath))
				mediaPath = system->getStartPath() + folder + file->getDisplayName() + ext;
			else if (ext == ".jpg" && !Utils::FileSystem::exists(mediaPath))
				mediaPath = system->getStartPath() + folder + file->getDisplayName() + "-" + suffix + ".png";

			if (mdd.id == MetaDataId::Image && !Utils::FileSystem::exists(mediaPath))
				mediaPath = system->getStartPath() + folder + file->getDisplayName() + ".jpg";
			if (mdd.id == MetaDataId::Image && !Utils::FileSystem::exists(mediaPath))
				mediaPath = system->getStartPath() + folder + file->getDisplayName() + ".png";

			if (Utils::FileSystem::exists(mediaPath))
			{
				auto relativePath = Utils::FileSystem::createRelativePath(mediaPath, system->getStartPath(), true);

				(mddPath ? mddPath : fileNode.appendChild(mdd.key)).setText(relativePath);
				knownMedias.insert(mediaPath);
				return true;
			}
		}

		if (mddPath)
		{
			mddPath.remove();
			return true;
		}

		return false;
	}

	inline int update(Utils::Xml::Node root, const std::vector<FileData*>& dirtyFiles, SystemData* system)
	{
		std::map<std::string, Utils::Xml::Node> xmlMap;

		for (Utils::Xml::Node fileNode = root.firstChild(); fileNode; fileNode = fileNode.next())
		{
			Utils::Xml::Node path = fileNode.child("path");
			if (path)
			{
				std::string nodePath = Utils::FileSystem::getCanonicalPath(Utils::FileSystem::resolveRelativePath(path.text(), system->getStartPath(), true));
				xmlMap[nodePath] = fileNode;
			}
		}

		// iterate through all files, checking if they're already in the XML
		int numUpdated = 0;
		for (auto file : dirtyFiles)
		{
			bool removed = false;

			// check if the file already exists in the XML
			// if it does, remove it before adding
			auto xmf = xmlMap.find(Utils::FileSystem::getCanonicalPath(file->getPath()));
			if (xmf != xmlMap.cend())
			{
				removed = true;
				xmf->second.remove();
			}

			const char* tag = (file->getType() == GAME) ? "game" : "folder";

			// it was either removed or never existed to begin with; either way, we can add it now
			if (addFileDataNode(root, file, tag, system))
				++numUpdated;   // Only if really added
			else if (removed)
				++numUpdated;   // Only if really removed
		}
		return numUpdated;
	}

	inline bool pack(Utils::Xml::Node root, SystemData* system)
	{
		std::set<std::string> files;

		for (const auto& file : Utils::FileSystem::getDirContent(system->getStartPath(), true))
			files.insert(Utils::FileSystem::getCanonicalPath(file));

		std::set<std::string> pathMdds;
		for (const auto& mdd : MetaDataList::getMDD())
			if (mdd.type == MetaDataType::MD_PATH)
				pathMdds.insert(mdd.key);

		bool dirty = false;

		for (Utils::Xml::Node fileNode = root.firstChild(); fileNode;)
		{
			Utils::Xml::Node next = fileNode.next();

			Utils::Xml::Node path = fileNode.child("path");
			if (!path)
			{
				dirty = true;
				fileNode.remove();
				fileNode = next;
				continue;
			}

			std::string gamePath = Utils::FileSystem::getCanonicalPath(Utils::FileSystem::resolveRelativePath(path.text(), system->getStartPath(), true));

			auto file = files.find(gamePath);
			if (file == files.cend())
			{
				dirty = true;
				fileNode.remove();
				fileNode = next;
				continue;
			}

			for (Utils::Xml::Node xelement = fileNode.firstChild(); xelement;)
			{
				Utils::Xml::Node current = xelement;
				xelement = xelement.next();

				std::string tag = current.name();
				if (pathMdds.find(tag) == pathMdds.cend())
					continue;

				std::string path = current.text();
				std::string mddFullPath = Utils::FileSystem::getCanonicalPath(Utils::FileSystem::resolveRelativePath(path, system->getStartPath(), true));

				if (mddFullPath.size() && files.find(mddFullPath) != files.cend())
					continue;

				if (mddFullPath.empty() || !Utils::FileSystem::exists(mddFullPath))
				{
					dirty = true;
					current.remove();
				}
			}

			fileNode = next;
		}
		return dirty;
	}

	inline bool clean(Utils::Xml::Node root, const std::vector<FileData*>& games, SystemData* system, std::set<std::string>& removed)
	{
		std::map<std::string, FileData*> fileMap;
		for (auto file : games)
			fileMap[Utils::FileSystem::getCanonicalPath(file->getPath())] = file;

		bool dirty = false;

		std::set<std::string> knownXmlPaths;
		std::set<std::string> knownMedias;

		for (Utils::Xml::Node fileNode = root.firstChild(); fileNode;)
		{
			Utils::Xml::Node next = fileNode.next();

			Utils::Xml::Node path = fileNode.child("path");
			if (!path)
			{
				dirty = true;
				fileNode.remove();
				fileNode = next;
				continue;
			}

			std::string gamePath = Utils::FileSystem::getCanonicalPath(Utils::FileSystem::resolveRelativePath(path.text(), system->getStartPath(), true));

			auto file = fileMap.find(gamePath);
			if (file == fileMap.cend())
			{
				dirty = true;
				fileNode.remove();
				fileNode = next;
				continue;
			}

			knownXmlPaths.insert(gamePath);

			for (const auto& mdd : MetaDataList::getMDD())
			{
				if (mdd.type != MetaDataType::MD_PATH)
					continue;

				Utils::Xml::Node mddPath = fileNode.child(mdd.key);

				std::string mddFullPath = (mddPath ? Utils::FileSystem::getCanonicalPath(Utils::FileSystem::resolveRelativePath(mddPath.text(), system->getStartPath(), true)) : "");
				if (!Utils::FileSystem::exists(mddFullPath))
				{
					dirty |= resolveMissingMedia(fileNode, mddPath, mdd, file->second, system, gamePath, knownMedias);
					continue;
				}

				knownMedias.insert(mddFullPath);
			}

			fileNode = next;
		}

		// iterate through all files, checking if they're already in the XML
		for (const auto& file : fileMap)
		{
			auto fileName = file.first;
			auto fileData = file.second;

			if (knownXmlPaths.find(fileName) != knownXmlPaths.cend())
				continue;

			const char* tag = (fileData->getType() == GAME) ? "game" : "folder";

			if (addFileDataNode(root, fileData, tag, system))
			{
				dirty = true;
			}
		}

		// Cleanup unknown files in system rom path
		auto allFiles = Utils::FileSystem::getDirContent(system->getStartPath(), true);
		for (const auto& dirFile : allFiles)
		{
			if (knownXmlPaths.find(dirFile) != knownXmlPaths.cend())
				continue;

			if (knownMedias.find(dirFile) != knownMedias.cend())
				continue;

			if (dirFile.empty())
				continue;

			if (Utils::FileSystem::isDirectory(dirFile))
				continue;

			std::string parent = Utils::String::toLower(Utils::FileSystem::getFileName(Utils::FileSystem::getParent(dirFile)));
			if (parent != "images" && parent != "videos" && parent != "manuals" && parent != "downloaded_images" && parent != "downloaded_videos")
				continue;

			if (Utils::FileSystem::getParent(Utils::FileSystem::getParent(dirFile)) != system->getStartPath())
				if (Utils::FileSystem::getFileName(Utils::FileSystem::getParent(Utils::FileSystem::getParent(dirFile))) != "media")
					continue;

			std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(dirFile));
			if (ext == ".txt" || ext == ".xml" || ext == ".old")
				continue;

			removed.insert(dirFile);
		}
		return dirty;
	}
}   // namespace OldGamelists

#endif   // ES_TESTS_OLD_GAMELISTS_H
