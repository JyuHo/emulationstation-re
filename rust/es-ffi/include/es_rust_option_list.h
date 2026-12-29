#pragma once
#ifndef ES_RUST_OPTION_LIST_H
#define ES_RUST_OPTION_LIST_H

// Part of es_rust.h: the state and rules of OptionListComponent (es-utils/src/option_list.rs).
// C++ keeps the objects (T) at the same indexes and builds the components.

#include "es_rust_text.h"

extern "C"
{
	struct EsOptionList;
	typedef void (*EsOptionListWarn)(void* context, EsText message);
	typedef bool (*EsOptionListSame)(void* context, int32_t index);   // compares entry[index] with a target
	typedef void (*EsOptionListCountText)(void* context, int32_t count, void* out, EsAppend append);

	EsOptionList* es_option_list_new(bool multiSelect, bool multiSelectShowNames);
	void es_option_list_free(EsOptionList* list);

	int32_t es_option_list_add_ex(EsOptionList* list, EsText name, EsText description, bool selected, bool treeChild, bool distinct);   // index, or -1 when ignored
	int32_t es_option_list_add(EsOptionList* list, EsText name, bool selected, bool distinct, bool treeChild);
	void es_option_list_add_group(EsOptionList* list, EsText name);
	struct EsOptionListRemoval
	{
		int32_t index;   // -1 when not found
		bool selectedFirst;
	};
	EsOptionListRemoval es_option_list_remove(EsOptionList* list, EsText name);
	void es_option_list_clear(EsOptionList* list);
	void es_option_list_select_first(EsOptionList* list);
	bool es_option_list_finish_range(EsOptionList* list);   // true when it selected the first entry
	void es_option_list_select_all(EsOptionList* list);
	void es_option_list_select_none(EsOptionList* list);
	bool es_option_list_has_selection(const EsOptionList* list);
	int32_t es_option_list_size(const EsOptionList* list);

	void es_option_list_selected_name(const EsOptionList* list, void* out, EsAppend append);
	int32_t es_option_list_selected_index(const EsOptionList* list);   // -1 when none
	int32_t es_option_list_selected_id(const EsOptionList* list, void* context, EsOptionListWarn warn);   // 0 and a warning when none
	bool es_option_list_changed(const EsOptionList* list, void* context, EsOptionListSame sameAsFirst);
	bool es_option_list_item_display_name(const EsOptionList* list, void* context, EsOptionListSame same, void* out, EsAppend append);

	bool es_option_list_entry_name(const EsOptionList* list, int32_t index, void* out, EsAppend append);
	bool es_option_list_entry_description(const EsOptionList* list, int32_t index, void* out, EsAppend append);
	bool es_option_list_entry_group(const EsOptionList* list, int32_t index, void* out, EsAppend append);
	bool es_option_list_entry_selected(const EsOptionList* list, int32_t index);
	bool es_option_list_entry_tree_child(const EsOptionList* list, int32_t index);

	bool es_option_list_toggle(EsOptionList* list, int32_t index);   // new selected state
	bool es_option_list_choose(EsOptionList* list, int32_t index, void* context, EsOptionListWarn warn);
	bool es_option_list_move(EsOptionList* list, bool right, void* context, EsOptionListWarn warn);   // false when empty
	bool es_option_list_refill_finish(EsOptionList* list, bool currentDiffersFromInitial, void* context, EsOptionListSame sameCurrent);

	enum EsOptionListShown : uint8_t
	{
		ES_OPTION_LIST_SHOWN_NOTHING,
		ES_OPTION_LIST_SHOWN_SINGLE,
		ES_OPTION_LIST_SHOWN_NAMES,
		ES_OPTION_LIST_SHOWN_COUNT
	};
	EsOptionListShown es_option_list_shown(const EsOptionList* list, void* context, EsOptionListCountText countText, void* out, EsAppend append);

	struct EsOptionListHelp
	{
		bool change;
		bool select;
	};
	EsOptionListHelp es_option_list_help(const EsOptionList* list);

	void es_option_list_popup_opened(EsOptionList* list);
	bool es_option_list_popup_closed(EsOptionList* list);   // true when a fill is waiting
	bool es_option_list_request_fill(EsOptionList* list);   // true when the popup is closed and it can run now
	bool es_option_list_can_apply_fill(const EsOptionList* list);
	bool es_option_list_take_fill(EsOptionList* list);
	bool es_option_list_popup_open(const EsOptionList* list);
	bool es_option_list_has_pending_fill(const EsOptionList* list);
}

#endif   // ES_RUST_OPTION_LIST_H
