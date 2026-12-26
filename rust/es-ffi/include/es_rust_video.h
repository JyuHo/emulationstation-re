#pragma once
#ifndef ES_RUST_VIDEO_H
#define ES_RUST_VIDEO_H

// Part of es_rust.h: the playing of the videos (es-utils/src/video.rs).

#include "es_rust_text.h"

#include <cstdint>

extern "C"
{
	struct EsPlayback
	{
		float fade;           // from 0, not visible, to 1
		uint32_t startTime;   // of a delayed video
		bool isDelayed;
		bool isPlaying;
		bool isWaiting;   // it was asked for, and its first picture is not there yet
	};
	struct EsVideoView
	{
		bool isShown;
		bool isOnlyCovered;   // by a menu, or it is disabled: the video will go on
		bool isNew;           // another video than the one that plays
	};
	enum EsVideoInterruption : uint8_t
	{
		ES_VIDEO_GOES_ON,
		ES_VIDEO_PAUSE,
		ES_VIDEO_STOP
	};
	enum EsVideoStart : uint8_t
	{
		ES_VIDEO_ALREADY_ASKED,
		ES_VIDEO_LATER,
		ES_VIDEO_NOW
	};

	EsVideoInterruption es_video_interruption(EsPlayback* video, const EsVideoView* view);
	EsVideoStart es_video_start(EsPlayback* video, uint32_t delay, uint32_t now);   // in milliseconds
	bool es_video_is_due(EsPlayback* video, uint32_t now);                          // the delay is over: it has to start
	void es_video_settle(EsPlayback* video);                                        // a video that plays is no longer waited for
	void es_video_started(EsPlayback* video, bool hasDelay);
	void es_video_advance(EsPlayback* video, int32_t elapsed);

	float es_video_effect_scale(uint8_t effect, float fade);   // VideoVlcEffect
	float es_video_snapshot_opacity(float fade, uint8_t own, bool hasStoryboard);
	void es_video_subtitles(EsText game, EsText system, int32_t end, bool isAlways, void* out, EsAppend append);   // end in seconds
}

#endif   // ES_RUST_VIDEO_H
