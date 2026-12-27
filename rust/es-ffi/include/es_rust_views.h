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

	// The window that shows a picture (es-utils/src/image_viewer.rs)
	struct EsZoom
	{
		float scale;
		float origin[2];   // the part of the picture that is in the middle of the screen, from 0 to 1
	};
	EsZoom es_zoom_filling(const EsZoom* zoom, const float (*size)[2], const float (*screen)[2]);
	EsZoom es_zoom_towards(const EsZoom* from, const EsZoom* to, float time);   // time from 0 to 1
	void es_zoom_grow(EsZoom* zoom, float difference);
	void es_zoom_drag(EsZoom* zoom, const float (*size)[2], int32_t x, int32_t y);   // by a number of pixels

	size_t es_pdf_page_count(EsTexts lines);   // from the lines of pdfinfo
	// Gives the arguments of pdftoppm for one page, then the path of the picture that it makes
	void es_pdf_page(EsText pdf, EsText folder, size_t page, uint32_t dpi, void* out, EsAppend add);

	// The pages of a comic book in their order, by their place in the files
	void es_comic_pages(EsTexts files, void* out, void (*add)(void* out, size_t place));
	bool es_path_stays_in_folder(EsText name);   // false if a name of an archive leads out of the folder it is extracted to

	// The name and the value of each line of batocera-info (es-utils/src/system_information.rs)
	void es_system_information(EsTexts lines, void* out, void (*add)(void* out, EsText name, EsText value));

	// The window that lets the user choose a file (es-utils/src/file_browser.rs)
	struct EsBrowserFile
	{
		EsText path;
		bool isFolder;
		bool isHidden;
	};
	struct EsBrowserFiles
	{
		const EsBrowserFile* items;
		size_t count;
	};
	enum EsBrowserKind : uint8_t
	{
		ES_BROWSER_DRIVE,
		ES_BROWSER_FOLDER,
		ES_BROWSER_IMAGE,
		ES_BROWSER_VIDEO,
		ES_BROWSER_DOCUMENT
	};
	// types: FileTypes of GuiFileBrowser.h. extensions: those that can be chosen among the other files, all if it is empty
	void es_browser_entries(EsBrowserFiles files, uint8_t types, EsTexts extensions, void* out, void (*add)(void* out, size_t place, EsBrowserKind kind));
}

#endif   // ES_RUST_VIEWS_H
