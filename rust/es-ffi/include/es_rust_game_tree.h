#pragma once
#ifndef ES_RUST_GAME_TREE_H
#define ES_RUST_GAME_TREE_H

// The games and the folders of all the systems, with what is in what (es-utils/src/game_tree.rs). Any thread can use them.

#include "es_rust_text.h"

class FileData;
struct EsMetadata;   // of es_rust.h

extern "C"
{
	// An entry. It never becomes the one of another: nothing answers for an entry that was removed
	struct EsTreeId
	{
		uint32_t place;
		uint32_t turn;
	};

	struct EsTreeEntry
	{
		FileData* value;
		EsText path;
		const EsTreeId* source;   // the entry of the system, for the one of a collection
		const EsMetadata* fields;   // null for the one of a collection
		uint32_t system;            // the one that shows it (es_rust_library.h)
		uint8_t kind;   // a FileType: the ones that a walk wants are added
		bool isVirtual;   // a folder whose games are in another one
		bool isWhole;   // a walk gives this virtual folder in place of what is in it
	};

	enum EsTreeAnswer : uint8_t
	{
		ES_TREE_GIVE,
		ES_TREE_SKIP,   // but not what is in it
		ES_TREE_HIDE   // with all that is in it
	};
	struct EsTreeAsked
	{
		void* context;
		EsTreeAnswer (*ask)(void* context, FileData* value);   // null: all the entries are given
	};

	// Receives entries, all at once. The list is only valid during the call
	typedef void (*EsTreeGive)(void* out, FileData* const* values, size_t count);

	EsTreeId es_tree_add(const EsTreeEntry* entry);
	void es_tree_remove(EsTreeId id);   // also from its folder

	void es_tree_path(EsTreeId id, void* out, EsAppend append);   // the one of the source, if it has one
	bool es_tree_is_remote(EsTreeId id);   // the same
	void es_tree_set_remote(EsTreeId id, bool isRemote);
	FileData* es_tree_parent(EsTreeId id);   // null if it is not in a folder

	size_t es_tree_count(EsTreeId folder);
	void es_tree_children(EsTreeId folder, void* out, EsTreeGive give);
	void es_tree_add_child(EsTreeId folder, EsTreeId child, bool isHome);   // not home: it is only shown there
	void es_tree_remove_child(EsTreeId folder, EsTreeId child);   // the last one takes its place
	void es_tree_take(EsTreeId folder, bool onlyVirtual, void* out, EsTreeGive give);   // empties the folder, or takes its virtual folders
	void es_tree_remove_shown(EsTreeId folder, EsTreeId game);   // from this folder and from those that are in it
	void es_tree_set_order(EsTreeId folder, const EsTreeId* order, size_t count);

	FileData* es_tree_find(EsTreeId folder, EsText path);   // null if there is none
	void es_tree_walk(EsTreeId folder, uint8_t kinds, bool withVirtual, EsTreeAsked asked, void* out, EsTreeGive give);
}

#endif   // ES_RUST_GAME_TREE_H
