#pragma once
#ifndef ES_RUST_DATE_TIME_H
#define ES_RUST_DATE_TIME_H

// Part of es_rust.h: the date and time components (es-utils/src/date_time.rs).

#include "es_rust_text.h"

extern "C"
{
	// Local fields of a timestamp, like struct tm, and whether local time is in DST
	struct EsDateTimeFields
	{
		int32_t year;    // since 1900
		int32_t month;   // 0 is January
		int32_t day;
		int32_t hour;
		int32_t minute;
		int32_t second;
		int32_t isDst;
	};
	struct EsDateTimeSize
	{
		float width;
		float height;
	};

	// What the components ask of C++: the time zone, the localized texts and the font
	struct EsDateTimeOps
	{
		void* context;   // given back to the functions
		int64_t (*now)(void* context);
		int64_t (*toTime)(void* context, EsDateTimeFields date);                // mktime: -1 when it cannot
		void (*fromTime)(void* context, int64_t time, EsDateTimeFields* out);   // localtime
		void (*systemDateFormat)(void* context, void* out, EsAppend append);
		void (*elapsed)(void* context, int64_t time, void* out, EsAppend append);
		void (*unknown)(void* context, void* out, EsAppend append);
		EsDateTimeSize (*measure)(void* context, EsText text);   // Font::sizeText
	};

	// DateTimeComponent: a date, a time, the time since then or the translated "Unknown"
	struct EsDateTimeComponent;
	EsDateTimeComponent* es_date_time_component_new(const EsDateTimeOps* ops);
	void es_date_time_component_free(EsDateTimeComponent* state);
	void es_date_time_component_set_value(EsDateTimeComponent* state, EsText value, const EsDateTimeOps* ops);
	void es_date_time_component_value(const EsDateTimeComponent* state, void* out, EsAppend append);
	void es_date_time_component_set_format(EsDateTimeComponent* state, EsText format);
	void es_date_time_component_set_display_relative(EsDateTimeComponent* state, bool displayRelative);
	void es_date_time_component_text(const EsDateTimeComponent* state, const EsDateTimeOps* ops, void* out, EsAppend append);

	// DateTimeEditComponent: a date and time that can be edited with the pad
	enum EsDateTimeDisplayMode : uint8_t
	{
		ES_DATE_TIME_DATE,
		ES_DATE_TIME_DATE_TIME,
		ES_DATE_TIME_RELATIVE_TO_NOW
	};
	enum EsDateTimeAction : uint8_t
	{
		ES_DATE_TIME_ACTION_NONE,
		ES_DATE_TIME_ACTION_OK,
		ES_DATE_TIME_ACTION_BACK,
		ES_DATE_TIME_ACTION_UP,
		ES_DATE_TIME_ACTION_DOWN,
		ES_DATE_TIME_ACTION_LEFT,
		ES_DATE_TIME_ACTION_RIGHT
	};
	struct EsDateTimeEditComponent;
	EsDateTimeEditComponent* es_date_time_edit_new(void);
	void es_date_time_edit_free(EsDateTimeEditComponent* state);
	void es_date_time_edit_set_display_mode(EsDateTimeEditComponent* state, EsDateTimeDisplayMode mode, const EsDateTimeOps* ops);
	void es_date_time_edit_set_value(EsDateTimeEditComponent* state, EsText value, const EsDateTimeOps* ops);
	void es_date_time_edit_value(const EsDateTimeEditComponent* state, void* out, EsAppend append);
	void es_date_time_edit_set_uppercase(EsDateTimeEditComponent* state, bool uppercase);
	void es_date_time_edit_set_auto_size(EsDateTimeEditComponent* state, bool autoSize);
	bool es_date_time_edit_update(EsDateTimeEditComponent* state, int32_t delta);
	void es_date_time_edit_display(const EsDateTimeEditComponent* state, const EsDateTimeOps* ops, void* out, EsAppend append);
	struct EsDateTimeEditText
	{
		bool resized;
		float width;
		float height;
	};
	void es_date_time_edit_text_built(EsDateTimeEditComponent* state, EsText text, float width, float height, const EsDateTimeOps* ops,
	    EsDateTimeEditText* out);
	struct EsDateTimeEditInput
	{
		bool handled;
		bool updateText;
	};
	void es_date_time_edit_input(EsDateTimeEditComponent* state, EsDateTimeAction action, const EsDateTimeOps* ops, EsDateTimeEditInput* out);
	bool es_date_time_edit_box(const EsDateTimeEditComponent* state, float out[4]);
}

#endif   // ES_RUST_DATE_TIME_H
