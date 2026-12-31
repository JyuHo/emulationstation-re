#pragma once
#ifndef ES_RUST_CORE_COMPONENTS_A_H
#define ES_RUST_CORE_COMPONENTS_A_H

// Part of es_rust.h: pure rules of the base components and of the menus that are still in C++
// (es-utils/src/core_components_a.rs).

#include "es_rust_menu.h"

struct EsStoryPlayer;

extern "C"
{
	enum EsComponentClip : uint8_t
	{
		ES_COMPONENT_CLIP_NONE,
		ES_COMPONENT_CLIP_CHILDREN,
		ES_COMPONENT_CLIP_RECT
	};
	enum EsComponentHoverEvent : uint8_t
	{
		ES_COMPONENT_HOVER_ENTER = 1,
		ES_COMPONENT_HOVER_MOVE = 2,
		ES_COMPONENT_HOVER_LEAVE = 4
	};
	struct EsComponentHover
	{
		bool isOver;
		uint8_t events;
	};
	enum EsComponentAction : uint8_t
	{
		ES_COMPONENT_ACTION_IGNORED,
		ES_COMPONENT_ACTION_HANDLED,
		ES_COMPONENT_ACTION_FORWARD
	};
	enum EsComponentClick : uint8_t
	{
		ES_COMPONENT_CLICK_IGNORED,
		ES_COMPONENT_CLICK_CAPTURED,
		ES_COMPONENT_CLICK_RELEASED,
		ES_COMPONENT_CLICK_RELEASED_AND_ACTED,
		ES_COMPONENT_CLICK_CONSUMED
	};
	enum EsComponentListMouse : uint8_t
	{
		ES_COMPONENT_LIST_MOUSE_IGNORED,
		ES_COMPONENT_LIST_MOUSE_PRESS,
		ES_COMPONENT_LIST_MOUSE_RELEASE,
		ES_COMPONENT_LIST_MOUSE_CONSUMED
	};
	enum EsComponentAddRow : uint8_t
	{
		ES_COMPONENT_ADD_ROW_NONE,
		ES_COMPONENT_ADD_ROW_SELECT_LAST,
		ES_COMPONENT_ADD_ROW_REFRESH
	};
	enum EsComponentStoryboardSelect : uint8_t
	{
		ES_COMPONENT_STORYBOARD_ALREADY,
		ES_COMPONENT_STORYBOARD_MISSING,
		ES_COMPONENT_STORYBOARD_REPLACE
	};
	enum EsComponentMovePrompt : uint8_t
	{
		ES_COMPONENT_MOVE_PROMPT_NONE,
		ES_COMPONENT_MOVE_PROMPT_UP_DOWN,
		ES_COMPONENT_MOVE_PROMPT_LEFT_RIGHT,
		ES_COMPONENT_MOVE_PROMPT_ALL
	};
	enum EsComponentMenuMove : uint8_t
	{
		ES_COMPONENT_MENU_MOVE_NONE,
		ES_COMPONENT_MENU_MOVE_DOWN,
		ES_COMPONENT_MENU_MOVE_UP_WITH_BUTTONS,
		ES_COMPONENT_MENU_MOVE_UP_TO_LIST
	};
	enum EsComponentStackKind : uint8_t
	{
		ES_COMPONENT_STACK_PICTURE,
		ES_COMPONENT_STACK_TEXT,
		ES_COMPONENT_STACK_NORMAL
	};
	struct EsComponentAppearStart
	{
		float from[2];
		bool isInstant;
		bool usesOpacity;
		bool usesScale;
	};
	struct EsComponentAppearFrame
	{
		bool hasOpacity;
		uint8_t opacity;
		bool hasScale;
		float scale;
		bool hasPosition;
		float position[2];
	};

	// Base component rules
	void es_components_center(const float position[2], const float size[2], const float origin[2], float out[2]);
	bool es_components_relayout_children(bool hasChildren, const float oldClient[4], const float newClient[4]);
	EsComponentClip es_components_clip_action(bool clipsChildren, const float clip[4], bool launchTransition);
	bool es_components_custom_clip_active(const float clip[4], bool launchTransition);
	EsComponentHover es_components_hover(bool visible, bool contains, bool wasOver);
	EsComponentAction es_components_action(EsText action, bool hasParent);
	EsComponentClick es_components_click(int32_t button, bool hasAction, bool pressed, bool wasPressed, bool isOver);
	EsComponentListMouse es_components_list_mouse(int32_t button, bool pressed, bool hasCapture);

	// Theme, properties and children
	bool es_components_binding_name(EsText name, void* out, EsAppend append);   // true: gives the name without _binding
	void es_components_theme_pos(const float value[2], const float offset[2], const float scale[2], float out[2]);
	float es_components_theme_axis(float value, float offset, float scale);      // value * scale + offset
	float es_components_theme_scaled(float value, float scale);
	void es_components_theme_scaled_pair(const float value[2], const float scale[2], float out[2]);
	void es_components_theme_padding(const float padding[4], const float scale[2], float out[4]);
	bool es_components_theme_origin_applies(uint32_t flags, bool hasOrigin);
	float es_components_theme_z_index(uint32_t flags, bool hasValue, float value, float defaultIndex);
	bool es_components_theme_visible(uint32_t flags, bool hasValue, bool value, bool current);
	uint8_t es_components_theme_opacity(float fraction);
	void es_components_theme_clip_rect(uint32_t flags, bool hasValue, const float value[4], const float screen[2], float out[4]);
	bool es_components_theme_clip_children(bool hasValue, bool value, bool current);
	bool es_components_sound_property(EsText name);
	uint8_t es_components_child_defaults(bool hasPos, bool hasX, bool hasY, bool hasSize, bool hasMinSize, bool hasMaxSize, bool hasWidth,
	    bool hasHeight);   // bit 1: default position, bit 2: default size
	bool es_components_child_skipped(EsText type);   // "shader"
	uint8_t es_components_extra_child_visit(bool visible, uint32_t extraType, bool hasBindings);   // bit 1: visit, bit 2: keep

	// Help prompts
	bool es_components_help_updates_current(bool isCurrent, EsText tag);
	bool es_components_list_move_prompt(size_t count, EsTexts prompts);
	EsComponentMovePrompt es_components_grid_move_prompt(int32_t width, int32_t height, EsTexts prompts);

	// Lists, tabs and grids
	float es_components_list_row_height(EsNumbers heights);
	float es_components_tab_width(EsNumbers widths);
	float es_components_list_row_inset(bool selectable);
	float es_components_list_row_room(float width, bool selectable);
	float es_components_sum_numbers(EsNumbers values);
	bool es_components_cursor_in_range(int32_t cursor, int32_t count);
	bool es_components_can_say_selected(bool readOnly, int32_t cursor, int32_t count);
	EsComponentAddRow es_components_add_row_action(int32_t cursor, size_t count, bool firstSelectable, bool isFocused, bool setCursorHere);
	bool es_components_remove_last_group(size_t count, bool lastIsGroup);
	bool es_components_group_visible(bool forceVisible, bool themeVisible);
	int32_t es_components_rtl_alignment(bool isRtl, int32_t alignment);
	bool es_components_tab_uses_normal_color(int32_t row, int32_t cursor, bool invertWhenSelected);
	void es_components_grid_separators(EsComponent* grid, bool debug, uint32_t separator);

	// Menus
	EsMenuPicture es_components_menu_picture(bool hasImage, bool replaceTitle);
	bool es_components_menu_description_always(bool hasDescription, bool multiLine);
	EsComponentMenuMove es_components_menu_unhandled(bool isDown, bool isUp, bool hasButtons);
	bool es_components_menu_tabs_take(bool hasTabs, int32_t tabCount, bool selectedIsButtons, bool leftOrRight);
	bool es_components_menu_tabs_consume(bool isHat, int32_t value);

	// Scrollbar, multiline entry, slider speech and stack panel
	void es_components_scrollbar_from_theme(EsComponent* bar, bool hasColor, uint32_t color, bool hasSize, float size, bool hasCorner, float corner,
	    EsText alignment);
	void es_components_scrollbar_from_menu(EsComponent* bar, bool hasTheme, uint32_t scrollbarColor, uint32_t textColor, float size, float corner,
	    EsText alignment);
	uint32_t es_components_multiline_color(uint32_t color);
	void es_components_slider_speech(float value, EsText suffix, void* out, EsAppend append);
	bool es_components_stack_orientation(EsText orientation);
	float es_components_stack_separator(float value, bool horizontal, const float* parent, const float screen[2]);
	EsComponentStackKind es_components_stack_kind(bool horizontal, bool isPicture, bool isTextComponent);
	bool es_components_stack_is_text(bool horizontal, bool isTextComponent);
	void es_components_stack_child_size(bool horizontal, const float stack[2], float roomWidth, const float child[2], float out[2]);
	void es_components_stack_picture_max(bool horizontal, const float child[2], const float stack[2], float out[2]);
	void es_components_stack_text_size(float roomWidth, float naturalWidth, float height, float out[2]);
	bool es_components_stack_needs_layout(const float before[2], const float after[2], const float last[2]);

	// Animations
	bool es_components_instant_transition(EsText powerSaverMode, EsText transitionStyle);
	EsComponentAppearStart es_components_appear_start(const float from[2], const float to[2], uint32_t flags, bool isInstant);
	EsComponentAppearFrame es_components_appear_frame(const float from[2], const float to[2], bool usesOpacity, bool usesScale, float baseScale,
	    uint8_t baseOpacity, float percent, const float size[2], float currentScale, bool isOver);

	// Storyboards
	bool es_components_storyboard_has(const EsStoryPlayer* player, EsText name, bool compareEmptyName);
	EsComponentStoryboardSelect es_components_storyboard_select(const EsStoryPlayer* player, EsText name, bool exists);
	bool es_components_storyboard_running(const EsStoryPlayer* player, EsText name);
}

#endif   // ES_RUST_CORE_COMPONENTS_A_H
