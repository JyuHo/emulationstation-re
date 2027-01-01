#pragma once
#ifndef ES_RUST_COMPONENT_H
#define ES_RUST_COMPONENT_H

// Part of es_rust.h: what a component of the interface keeps (es-utils/src/component.rs and component_state.rs), and what is in it
// (es-ffi/src/component_tree.rs).

#include "es_rust_text.h"

extern "C"
{
	// Where a component is. The origins are parts of the size
	struct EsComponentPlace
	{
		float position[3];
		float origin[2];
		float rotationOrigin[2];
		float size[2];
		float scaleOrigin[2];
		float screenOffset[2];
		float padding[4];   // left, top, right, bottom
		float clip[4];
		float rotation;   // in radians
		float scale;
		float zIndex;
		uint8_t opacity;
		bool isVisible;
	};
	// What the properties are parts of
	struct EsComponentSpace
	{
		float parent[4];   // x, y, width and height of the inside of the parent, or the screen without one
		float screen[2];
	};
	enum EsComponentValueKind : uint8_t
	{
		ES_COMPONENT_NONE,
		ES_COMPONENT_NUMBER,
		ES_COMPONENT_PAIR,
		ES_COMPONENT_AREA,
		ES_COMPONENT_BOOL
	};
	struct EsComponentValue
	{
		EsComponentValueKind kind;
		bool isTrue;
		float numbers[4];   // of a pair or an area
		double number;
	};
	enum EsComponentChangeKind : uint8_t
	{
		ES_CHANGE_NONE,
		ES_CHANGE_POSITION,
		ES_CHANGE_SIZE,
		ES_CHANGE_ORIGIN,
		ES_CHANGE_ROTATION_ORIGIN,
		ES_CHANGE_SCALE_ORIGIN,
		ES_CHANGE_SCREEN_OFFSET,
		ES_CHANGE_ROTATION,   // in degrees
		ES_CHANGE_Z_INDEX,
		ES_CHANGE_SCALE,
		ES_CHANGE_OPACITY,   // 0 to 255
		ES_CHANGE_CLIP,
		ES_CHANGE_PADDING,
		ES_CHANGE_VISIBLE   // 0 or 1
	};
	struct EsComponentChange
	{
		EsComponentChangeKind kind;
		float numbers[4];
	};

	// What a component keeps between two frames. Rust owns it, and C++ reads and writes its fields.
	struct EsComponent
	{
		EsComponentPlace place;
		float bounds[4];       // the place and the size as parts of the parent
		float transform[16];   // out of date while isMoved
		float defaultZIndex;
		uint8_t ambientOpacity;
		bool isShowing;
		bool isMoved;
		bool isToSort;   // the order of the children has changed
		bool isUnderMouse;
		bool clipsChildren;

		// Changed by the functions below only
		void* owner;   // the C++ object
		EsComponent* parent;
		EsComponent* const* children;   // the last one is drawn over the others
		size_t childCount;
	};
	EsComponent* es_component_new(void* owner);
	// null does nothing
	void es_component_free(EsComponent* component);
	void es_component_update_transform(EsComponent* component, const float turned[2]);   // turned: the size for the rotation
	uint8_t es_component_seen_opacity(const EsComponent* component);
	void es_component_place_in(const EsComponent* component, const float parent[4], float out[4]);   // parent: its inside
	void es_component_room(const EsComponent* component, const float size[2], float out[4]);         // where its children can be
	EsComponentValue es_component_read(const EsComponent* component, EsText name, const EsComponentSpace* space);
	// What the property changes: the caller does it
	EsComponentChange es_component_write(EsComponent* component, EsText name, const EsComponentValue* value, const EsComponentSpace* space);

	// What is in what
	void es_component_add_child(EsComponent* component, EsComponent* child);      // takes it out of where it was
	bool es_component_remove_child(EsComponent* component, EsComponent* child);   // false if it was in another one
	void es_component_set_parent(EsComponent* child, EsComponent* parent);        // the list of the parent does not change
	void es_component_clear_children(EsComponent* component);
	bool es_component_has_child(const EsComponent* component, const EsComponent* child);
	void es_component_set_z_index(EsComponent* component, float index);
	void es_component_sort_children(EsComponent* component);
}

#endif   // ES_RUST_COMPONENT_H
