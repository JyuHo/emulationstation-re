#pragma once
#ifndef ES_RUST_VIEWS_H
#define ES_RUST_VIEWS_H

// The part of es_rust.h for the views of the lists of games, see views/ViewController.h.

#include "es_rust_text.h"

extern "C"
{
	// A view of the theme
	struct EsGameView
	{
		EsText name;
		EsText base;   // the one that it is made from. Empty for a view of ES
	};
	struct EsGameViews
	{
		const EsGameView* items;
		size_t count;
	};
	struct EsGameViewWanted
	{
		EsText everywhere;   // the choice of the user for all the systems
		EsText here;         // the one for this system
		EsText byDefault;    // the one of the theme
	};
	struct EsGameViewChoice
	{
		EsText name;    // of the view if the theme made it, else empty. One of those that are wanted
		uint8_t kind;   // ViewController::GameListViewType, never AUTOMATIC
		bool hasCommonGrid;   // the size of the grid is the one for all the systems
		// The games tell the view: one with a video, then one with a thumbnail. The kind is for those that have neither
		bool looksForVideos;
		bool looksForThumbnails;
	};
	EsGameViewChoice es_game_view_choose(EsGameViews views, const EsGameViewWanted* wanted);

	enum EsViewTransition : uint8_t
	{
		ES_VIEW_INSTANT,
		ES_VIEW_FADE,
		ES_VIEW_SLIDE
	};
	EsViewTransition es_view_transition(EsText chosen, EsText byTheme, bool isInstant);

	int32_t es_game_lists_turn(int32_t current, int32_t count);   // by how many places the lists turn, so that this one is in the middle

	size_t es_game_pictures(size_t source, bool isVideo, uint8_t* ids);   // the MetaDataId to try for an ImageSource, 3 at most. Returns their number
	void es_most_players(EsText value, void* out, EsAppend append);       // in one digit: "4" for "1-4"
}

#endif   // ES_RUST_VIEWS_H
