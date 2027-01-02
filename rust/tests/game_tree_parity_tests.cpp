// Makes the same changes in the tree of the games kept in Rust and in the C++ code that it replaced
// (reference/OldGameTree.h), then compares the two. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_game_tree.h"
#include "reference/OldGameTree.h"
#include "utils/RustText.h"

#include <cstdio>
#include <map>
#include <memory>
#include <random>
#include <thread>

namespace
{
	using old_tree::File;
	using Utils::RustText::view;

	int failures = 0;

	void check(bool condition, const char* expression, int line, int round)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed in round %d\n", __FILE__, line, expression, round);
	}

#define CHECK(x) check((x), #x, __LINE__, mRound)

	std::mt19937_64 generator(20261227);   // always the same data, so a failure can be reproduced

	size_t below(size_t count)
	{
		return generator() % count;
	}

	// Rust only gives back the value of an entry: here, the old entry
	FileData* valueOf(File* file)
	{
		return reinterpret_cast<FileData*>(file);
	}

	void setFiles(void* out, FileData* const* files, size_t count) noexcept
	{
		auto& result = *static_cast<std::vector<File*>*>(out);
		result.clear();
		for (size_t i = 0; i < count; ++i)
			result.push_back(reinterpret_cast<File*>(files[i]));
	}

	int answerFor(int salt, const File* file)
	{
		return salt == 0 ? 0 : std::max(0, (file->number * 7 + salt) % 6 - 3);
	}

	EsTreeAnswer ask(void* context, FileData* value) noexcept
	{
		return static_cast<EsTreeAnswer>(answerFor(*static_cast<int*>(context), reinterpret_cast<File*>(value)));
	}

	class Pair
	{
	  public:
		explicit Pair(int round)
		    : mRound(round)
		{
			add(old_tree::FOLDER, nullptr);
			add(old_tree::FOLDER, nullptr);
		}

		~Pair()
		{
			for (const auto& [file, id] : mIds)
				es_tree_remove(id);
		}
		Pair(const Pair&) = delete;
		Pair& operator=(const Pair&) = delete;

		void change()
		{
			switch (below(12))
			{
			case 0:
				remove();
				break;
			case 1:
				removeChild();
				break;
			case 2:
				setRemote();
				break;
			case 3:
				if (below(3) == 0)
					takeVirtualFolders();
				break;
			case 4:
				removeShown();
				break;
			case 5:
				if (below(3) == 0)
					sort();
				break;
			case 6:
				show();
				break;
			default:
				addSome();
				break;
			}
		}

		void compare()
		{
			for (const auto& [file, id] : mIds)
			{
				std::string path;
				es_tree_path(id, &path, Utils::RustText::append);
				CHECK(path == file->getPath());
				CHECK(es_tree_is_remote(id) == file->getRemote());
				CHECK(es_tree_parent(id) == valueOf(file->parent));

				std::vector<File*> children;
				es_tree_children(id, &children, setFiles);
				CHECK(children == file->children && es_tree_count(id) == children.size());
				if (file->type != old_tree::FOLDER)
					continue;

				CHECK(es_tree_find(id, view("/none")) == nullptr);
				const std::string wanted = "/" + std::to_string(below(40));
				CHECK(es_tree_find(id, view(wanted)) == valueOf(file->findByPath(wanted)));
				compareWalks(file, id);
			}
			for (const EsTreeId id : mRemoved)
				CHECK(es_tree_parent(id) == nullptr && es_tree_count(id) == 0);
		}

		size_t size() const
		{
			return mFiles.size();
		}

	  private:
		int mRound;
		int mNumber = 0;
		std::vector<std::unique_ptr<File>> mFiles;
		std::map<File*, EsTreeId> mIds;
		std::vector<EsTreeId> mRemoved;

		File* any()
		{
			return mFiles[below(mFiles.size())].get();
		}

		File* anyFolder()
		{
			File* file = any();
			while (file->type != old_tree::FOLDER)
				file = any();
			return file;
		}

		File* add(old_tree::FileType type, File* source)
		{
			auto file = std::make_unique<File>();
			file->number = ++mNumber;
			file->type = type;
			file->source = source;
			file->path = source != nullptr ? "" : "/" + std::to_string(below(40));
			file->ownsChildren = type != old_tree::FOLDER || mNumber <= 2 || below(4) != 0;
			file->isWhole = !file->ownsChildren && below(3) == 0;
			const EsTreeEntry entry{ valueOf(file.get()), view(file->path), source != nullptr ? &mIds[source] : nullptr, nullptr, 0, static_cast<uint8_t>(type), !file->ownsChildren, file->isWhole };
			mIds[file.get()] = es_tree_add(&entry);
			mFiles.push_back(std::move(file));
			return mFiles.back().get();
		}

		void put(File* folder, File* file, bool isHome)
		{
			folder->addChild(file, isHome);
			es_tree_add_child(mIds[folder], mIds[file], isHome);
		}

		void addSome()
		{
			File* folder = anyFolder();
			if (!folder->ownsChildren)
				return;
			File* source = below(4) == 0 ? any() : nullptr;
			if (source != nullptr && (source->type != old_tree::GAME || source->source != nullptr))
				source = nullptr;
			const size_t kind = below(12);
			const auto type = source != nullptr || kind > 3 ? old_tree::GAME : (kind == 0 ? old_tree::PLACEHOLDER : old_tree::FOLDER);
			put(folder, add(type, source), true);
		}

		// A game of another folder
		void show()
		{
			File* folder = anyFolder();
			File* game = any();
			if (!folder->ownsChildren && game->type == old_tree::GAME)
				put(folder, game, false);
		}

		// A file that nothing else uses, as in ES. The folders that show it only keep an entry that is gone
		void remove()
		{
			File* file = any();
			if (file->number <= 2 || (file->type == old_tree::FOLDER && !file->children.empty()))
				return;
			for (const auto& other : mFiles)
				if (other->source == file)
					return;

			if (file->parent != nullptr)
				file->parent->removeChild(file);
			for (const auto& other : mFiles)
			{
				std::erase(other->children, file);
				// a game that this folder had, but did not show any more: the old code kept the address of the folder
				if (other->parent == file)
					other->parent = nullptr;
			}
			es_tree_remove(mIds[file]);
			mRemoved.push_back(mIds[file]);
			mIds.erase(file);
			std::erase_if(mFiles, [file](const auto& item)
			    { return item.get() == file; });
		}

		void removeChild()
		{
			File* folder = anyFolder();
			File* file = below(2) == 0 || folder->children.empty() ? any() : folder->children[below(folder->children.size())];
			folder->removeChild(file);
			es_tree_remove_child(mIds[folder], mIds[file]);
		}

		void setRemote()
		{
			File* file = any();
			file->isRemote = !file->isRemote;
			es_tree_set_remote(mIds[file], file->isRemote);
		}

		void takeVirtualFolders()
		{
			File* folder = anyFolder();
			std::vector<File*> taken;
			es_tree_take(mIds[folder], true, &taken, setFiles);
			CHECK(taken == folder->removeVirtualFolders());
		}

		void removeShown()
		{
			File* folder = anyFolder();
			File* game = any();
			if (game->type != old_tree::GAME)
				return;
			folder->removeFromVirtualFolders(game);
			es_tree_remove_shown(mIds[folder], mIds[game]);
		}

		void sort()
		{
			File* folder = anyFolder();
			std::sort(folder->children.begin(), folder->children.end(), [](const File* a, const File* b)
			    { return a->number > b->number; });
			// a game can be shown twice
			std::vector<EsTreeId> order;
			for (File* file : folder->children)
				order.push_back(mIds[file]);
			es_tree_set_order(mIds[folder], order.data(), order.size());
		}

		void compareWalks(File* folder, const EsTreeId& id)
		{
			const auto kinds = static_cast<uint8_t>(1 + below(3));
			const bool withVirtual = below(3) != 0;
			int salt = static_cast<int>(below(6));
			const auto answer = [salt](const File* file)
			{ return answerFor(salt, file); };

			std::vector<File*> old;
			folder->getFilesRecursive(old, kinds, withVirtual, answer);
			std::vector<File*> now;
			es_tree_walk(id, kinds, withVirtual, { &salt, salt == 0 ? nullptr : ask }, &now, setFiles);
			CHECK(now == old);
		}
	};

	// Systems are read at the same time
	void testThreads()
	{
		const int mRound = -1;
		std::vector<std::thread> threads;
		std::vector<size_t> counts(4);
		for (size_t i = 0; i < counts.size(); ++i)
			threads.emplace_back([&counts, i]
			    {
				const EsTreeEntry folder{ nullptr, view("/f"), nullptr, nullptr, 0, old_tree::FOLDER, false, false };
				const EsTreeId root = es_tree_add(&folder);
				std::vector<EsTreeId> games;
				for (int game = 0; game < 5000; ++game)
				{
					const EsTreeEntry entry{ reinterpret_cast<FileData*>(&counts), view("/g"), nullptr, nullptr, 0, old_tree::GAME, false, false };
					games.push_back(es_tree_add(&entry));
					es_tree_add_child(root, games.back(), true);
				}
				std::vector<File*> found;
				es_tree_walk(root, old_tree::GAME, true, {}, &found, setFiles);
				counts[i] = found.size();
				es_tree_take(root, false, &found, setFiles);
				for (const EsTreeId game : games)
					es_tree_remove(game);
				es_tree_remove(root); });
		for (auto& thread : threads)
			thread.join();
		CHECK(counts == std::vector<size_t>(4, 5000));
	}
}   // namespace

int main()
{
	size_t files = 0;
	for (int round = 0; round < 15000 && failures < 20; ++round)
	{
		Pair pair(round);
		for (size_t count = 20 + below(100); count > 0; --count)
			pair.change();
		pair.compare();
		files += pair.size();
	}
	testThreads();
	std::printf("%zu entries compared\n", files);
	if (failures == 0 && files > 300000)
		std::puts("all tests passed");
	return failures == 0 && files > 300000 ? 0 : 1;
}
