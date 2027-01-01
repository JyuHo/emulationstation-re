#pragma once
#ifndef ES_RUST_SYSTEM_SELECTION_H
#define ES_RUST_SYSTEM_SELECTION_H

// The visibility, groups and lookups of the systems (es-utils/src/system_selection.rs).
// The systems, their settings and the list of the systems stay in C++; Rust returns handles or decisions.

#include "es_rust_text.h"

extern "C"
{
	typedef void (*EsSystemSelectionNameAdd)(void* out, EsText name);

	struct EsSystemSelectionHost
	{
		void* context;

		bool (*isCollection)(void* context, void* system);
		bool (*isGroupSystem)(void* context, void* system);
		bool (*isGameSystem)(void* context, void* system);
		bool (*isHidden)(void* context, void* system);
		void (*name)(void* context, void* system, void* out, EsAppend append);
		// False when the system has no environment, else gives its group (which can be empty).
		bool (*group)(void* context, void* system, void* out, EsAppend append);
		bool (*autoUngroup)(void* context, void* system);
		bool (*boolSetting)(void* context, EsText key);
		bool (*isUIModeFull)(void* context);
		bool (*loadEmptySystems)(void* context);
		int32_t (*totalGames)(void* context, void* system);
		bool (*hasTheme)(void* context, void* system);
		size_t (*systemCount)(void* context);
		void* (*systemAt)(void* context, size_t place);
		// Randomizer::random(count), only called when there is a visible system.
		size_t (*random)(void* context, size_t count);
	};

	bool es_system_is_ungrouped(const EsSystemSelectionHost* host, void* system);
	bool es_system_is_group_child(const EsSystemSelectionHost* host, void* system);
	// Each matching system name once, in the order of the systems.
	void es_system_group_child_names(const EsSystemSelectionHost* host, EsText group, void* out, EsSystemSelectionNameAdd add);
	// The group system of a child, or the system itself.
	void* es_system_parent_group(const EsSystemSelectionHost* host, void* system);
	bool es_system_is_visible(const EsSystemSelectionHost* host, void* system);
	// Null when no visible game system exists.
	void* es_system_random(const EsSystemSelectionHost* host);
	// The first system with this name, without regard to case, or null.
	void* es_system_by_name(const EsSystemSelectionHost* host, EsText name);
	// The first visible system that has a theme, or null.
	void* es_system_first_visible(const EsSystemSelectionHost* host);
}

#endif   // ES_RUST_SYSTEM_SELECTION_H
