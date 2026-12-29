#pragma once
#ifndef ES_RUST_ONLINE_PAGES_H
#define ES_RUST_ONLINE_PAGES_H

// Part of es_rust.h: the pages of ES-ONLINE (es-utils/src/online_pages.rs).

#include "es_rust_settings_page.h"

extern "C"
{
	EsText es_online_avatar_name(size_t avatar);
	size_t es_online_avatar_find(EsText name);
	void es_online_avatar_file(EsText name, void* out, EsAppend append);
	void es_online_avatar_labels(void* out, void (*add)(void* out, EsRowLabel label));
	size_t es_online_profile_color(int32_t value);
	uint32_t es_online_profile_background(size_t color);
	size_t es_online_profile_color_count(void);

	struct EsOnlineFilter;
	EsOnlineFilter* es_online_filter_new(const EsText* games, size_t count);
	void es_online_filter_free(EsOnlineFilter* filter);
	size_t es_online_filter_genre_count(const EsOnlineFilter* filter);
	void es_online_filter_genre(const EsOnlineFilter* filter, size_t index, void* out, EsAppend append);
	size_t es_online_filter_chosen(const EsOnlineFilter* filter);
	bool es_online_filter_is_useful(const EsOnlineFilter* filter);
	void es_online_filter_choose(EsOnlineFilter* filter, size_t genre);
	size_t es_online_filter_next(const EsOnlineFilter* filter, int32_t step);
	bool es_online_filter_shows(const EsOnlineFilter* filter, size_t game);
	void es_online_filter_shown(const EsOnlineFilter* filter, void* out, void (*add)(void* out, size_t game));
	EsRowLabel es_online_genre_name(EsText genre);

	// The texts come in pieces, put end to end
	typedef void (*EsOnlineSay)(void* context, EsRowLabel piece);
	void es_online_service_online(bool hasProfile, EsText name, EsText friendCode, void* out, EsOnlineSay say);
	void es_online_service_challenges(EsText url, void* out, EsOnlineSay say);
	void es_online_service_achievements(EsText username, bool enabled, void* out, EsOnlineSay say);
	void es_online_service_netplay(bool enabled, void* out, EsOnlineSay say);
	void es_online_service_romm(EsText url, bool enabled, bool paired, EsText username, void* out, EsOnlineSay say);

	enum class EsOnlinePanelKind : uint8_t
	{
		Versus,
		Coop,
		Challenges,
		Profile,
	};
	struct EsOnlinePanel
	{
		EsOnlinePanelKind kind;
		EsRowLabel name;
		EsRowLabel details;
		uint32_t color;
	};
	size_t es_online_home_panel_count(void);
	EsOnlinePanel es_online_home_panel(size_t index);
	size_t es_online_home_move(size_t cursor, int32_t x, int32_t y, size_t count);
	void es_online_home_openness(float* openness, size_t count, size_t cursor, int32_t delta);

	enum class EsOnlineProfilePlace : uint8_t
	{
		Name,
		Key,
		Avatars,
		Colors,
		Save,
	};
	EsOnlineProfilePlace es_online_profile_initial_place(bool nameEmpty);
	enum class EsOnlineProfileChoice : uint8_t
	{
		TypeName,
		OpenKey,
		Colors,
		SavePlace,
		Save,
	};
	EsOnlineProfileChoice es_online_profile_choose(EsOnlineProfilePlace place);
	EsOnlineProfilePlace es_online_profile_after_name(EsText cleaned, EsOnlineProfilePlace place);
	bool es_online_profile_can_save(EsText name);
	struct EsOnlineProfileMove
	{
		EsOnlineProfilePlace place;
		size_t avatar;
		size_t color;
	};
	EsOnlineProfileMove es_online_profile_move(EsOnlineProfilePlace place, size_t avatar, size_t color, int32_t x, int32_t y, size_t avatarCount, size_t colorCount);

	enum class EsOnlineKeyActionKind : uint8_t
	{
		Type,
		Replace,
		Delete,
	};
	struct EsOnlineKeyAction
	{
		EsOnlineKeyActionKind kind;
		EsRowLabel name;
		EsRowLabel details;
	};
	void es_online_key_actions(bool hasProfile, void* out, void (*add)(void* out, const EsOnlineKeyAction* action));
	size_t es_online_key_move(size_t cursor, int32_t y, size_t count);
	enum class EsOnlineKeyUse : uint8_t
	{
		Invalid,
		Use,
		Confirm,
	};
	EsOnlineKeyUse es_online_key_use(EsText cleaned, EsText ownKey, bool hasProfile);
	enum class EsOnlineMessage : uint8_t
	{
		MissingName,
		InvalidKey,
		ConfirmUseKey,
		ConfirmDeleteProfile,
		ConfirmReplaceKey,
		NewKey,
	};
	EsRowLabel es_online_message(EsOnlineMessage message);
}

#endif   // ES_RUST_ONLINE_PAGES_H
