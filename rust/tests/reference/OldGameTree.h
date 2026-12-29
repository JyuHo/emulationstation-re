#pragma once
#ifndef ES_REFERENCE_OLD_GAME_TREE_H
#define ES_REFERENCE_OLD_GAME_TREE_H

// The C++ code of FileData and FolderData that es-utils/src/game_tree.rs replaced: what is in what, and the walks. What a
// list hides is told by the numbers of the entries.

#include <algorithm>
#include <stack>
#include <string>
#include <unordered_set>
#include <vector>

namespace old_tree
{
	enum FileType
	{
		GAME = 1,
		FOLDER = 2,
		PLACEHOLDER = 3
	};

	struct File
	{
		int number = 0;
		FileType type = GAME;
		std::string path;
		File* source = nullptr;
		bool ownsChildren = true;
		bool isWhole = false;
		bool isRemote = false;
		File* parent = nullptr;
		std::vector<File*> children;

		const std::string& getPath() const
		{
			return source != nullptr ? source->path : path;
		}

		bool getRemote() const
		{
			return source != nullptr ? source->isRemote : isRemote;
		}

		void addChild(File* file, bool assignParent)
		{
			children.push_back(file);
			if (assignParent)
				file->parent = this;
		}

		void removeChild(File* file)
		{
			auto it = std::find(children.begin(), children.end(), file);
			if (it != children.end())
			{
				file->parent = nullptr;
				std::iter_swap(it, children.end() - 1);
				children.pop_back();
			}
		}

		std::vector<File*> removeVirtualFolders()
		{
			std::vector<File*> removed;
			std::erase_if(children, [&removed](File* file)
			    {
				if (file->type != FOLDER || file->ownsChildren)
					return false;
				file->parent = nullptr;
				removed.push_back(file);
				return true; });
			return removed;
		}

		void removeFromVirtualFolders(File* game)
		{
			for (auto it = children.begin(); it != children.end(); ++it)
			{
				if ((*it)->type == FOLDER)
				{
					(*it)->removeFromVirtualFolders(game);
					continue;
				}

				if ((*it) == game)
				{
					children.erase(it);
					return;
				}
			}
		}

		File* findByPath(const std::string& wanted) const
		{
			std::stack<File*> stack;
			for (File* child : children)
				stack.push(child);

			while (!stack.empty())
			{
				File* item = stack.top();
				stack.pop();

				if (item->getPath() == wanted)
					return item;

				if (item->type != FOLDER)
					continue;

				for (File* child : item->children)
					stack.push(child);
			}

			return nullptr;
		}

		// `answer`: 0 to show an entry, 1 for a filter that leaves it out, 2 for an entry that is hidden
		template <typename Answer>
		void getFilesRecursive(std::vector<File*>& out, unsigned int typeMask, bool includeVirtualStorage, const Answer& answer) const
		{
			const auto isVirtualFolder = [](const File* file)
			{ return file->type != GAME && !file->ownsChildren; };

			for (File* it : children)
			{
				if (it->type & typeMask)
				{
					const int said = answer(it);
					if (said == 2)
						continue;
					if (said == 0 && (includeVirtualStorage || !isVirtualFolder(it)))
						out.push_back(it);
				}

				if (it->type != FOLDER)
					continue;

				if (!it->children.empty() && (includeVirtualStorage || !isVirtualFolder(it)))
				{
					if (!it->ownsChildren && it->isWhole)
						out.push_back(it);
					else
						it->getFilesRecursive(out, typeMask, includeVirtualStorage, answer);
				}
			}
		}
	};
}   // namespace old_tree

#endif   // ES_REFERENCE_OLD_GAME_TREE_H
