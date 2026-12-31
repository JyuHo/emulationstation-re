#pragma once
#ifndef ES_RUST_SYSTEM_GROUPS_H
#define ES_RUST_SYSTEM_GROUPS_H

// The groups of the systems, the one that comes after another, and what the games of a system add up to
// (es-utils/src/system_groups.rs). The places are those of the list of the systems.

#include "es_rust_text.h"

extern "C"
{
	struct EsGroupMember
	{
		EsText name;
		EsText group;
		bool isCollection;
		bool isGroup;
		bool isUngrouped;   // the user does not want it in its group, or does not want this group
	};
	struct EsGroupMembers
	{
		const EsGroupMember* items;
		size_t count;
	};

	struct EsSystemGroup
	{
		EsText name;
		ptrdiff_t place;   // -1 if it is not one of the systems
		bool isHidden;
		struct
		{
			const size_t* items;
			size_t count;
		} systems;
	};
	struct EsGroupsHost
	{
		void* context;
		void (*leave)(void* context, size_t place);   // a system that has the name of its group: it is in none
		void (*leaveAlone)(void* context, size_t place);   // the only one of its group, that does not need it
		void (*make)(void* context, const EsSystemGroup* group);
	};
	// Says which systems are not in a group after all, then the groups to make, in the order of their names
	void es_system_groups(EsGroupMembers systems, EsTexts hidden, bool hidesAlone, const EsGroupsHost* host);
	void es_system_group_names(EsGroupMembers systems, EsTexts hidden, void* out, EsAppend add);   // the ones that are not hidden

	// The place of the next visible system, or of the one before: it can be the same one. -1 if none is visible
	ptrdiff_t es_system_neighbor(size_t count, size_t from, bool isAfter, void* context, bool (*isVisible)(void* context, size_t place));

	struct EsPlayedGame
	{
		bool isFavorite;
		bool isHidden;
		EsText times;
		EsText seconds;
		EsText last;
	};
	struct EsGameTotals
	{
		int32_t favorites;
		int32_t hidden;
		int32_t played;   // the games that were played
		int32_t times;
		int64_t seconds;
		ptrdiff_t mostPlayed;   // -1 if no game was played
	};
	// `read` gives a game: its texts are valid until the next one. `append` receives the last date
	EsGameTotals es_system_totals(size_t count, void* context, EsPlayedGame (*read)(void* context, size_t place), void* last, EsAppend append);

	// The names of the first two games for the description of the folder of a system in a group
	void es_system_folder_names(EsTexts names, void* out, EsAppend append);
}

#endif   // ES_RUST_SYSTEM_GROUPS_H
