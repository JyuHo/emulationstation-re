#pragma once
#ifndef ES_RUST_STORYBOARDS_H
#define ES_RUST_STORYBOARDS_H

#include "es_rust_theme.h"

// The storyboards of the themes: es-utils/src/story_player.rs
extern "C"
{
	// The ones of an element, by event. null: none
	struct EsStoryboards;
	void es_storyboards_free(EsStoryboards* storyboards);
	EsStoryboards* es_storyboards_copy(const EsStoryboards* storyboards);
	// property: empty, or one that the storyboard has to move
	bool es_storyboards_have(const EsStoryboards* storyboards, EsText event, EsText property);
	// Turns on and off the animations that depend on what is shown, for the next players
	void es_storyboards_bind(const EsStoryboards* storyboards, const EsBinder* binder);

	// What moves. These functions must not throw. They can call the player, also to let it go
	struct EsStoryActor
	{
		void* component;
		void (*read)(void* component, EsText property, void* out, void (*take)(void* out, const EsThemeValue* value));
		void (*write)(void* component, EsText property, const EsThemeValue* value);
		void (*keepAwake)(bool isPlaying);   // each frame has to be drawn, or not any more
	};
	struct EsStoryPlayer;
	const EsStoryPlayer* es_story_player_new(const EsStoryboards* storyboards, EsText event, const EsStoryActor* actor);   // null: no such event
	// A null player is ignored: the functions that return bool give false
	void es_story_player_free(const EsStoryPlayer* player);
	void es_story_player_start(const EsStoryPlayer* player);   // from the start, with what the component had before
	void es_story_player_stop(const EsStoryPlayer* player);    // gives back what the component had before
	void es_story_player_pause(const EsStoryPlayer* player);
	bool es_story_player_update(const EsStoryPlayer* player, int32_t elapsed);   // false once it is over
	bool es_story_player_is_playing(const EsStoryPlayer* player);
	bool es_story_player_is_ending(const EsStoryPlayer* player);   // it plays, and it will end
	bool es_story_player_is_for(const EsStoryPlayer* player, EsText event);
	bool es_story_player_moves(const EsStoryPlayer* player, const EsStoryboards* storyboards, EsText property);   // even if it is turned off
	void es_story_player_forget_initial(const EsStoryPlayer* player);   // the component keeps what it has now
	void es_story_player_enable(const EsStoryPlayer* player, EsText property, bool isEnabled);
}

#endif   // ES_RUST_STORYBOARDS_H
