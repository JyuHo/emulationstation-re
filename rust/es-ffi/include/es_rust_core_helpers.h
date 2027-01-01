#pragma once
#ifndef ES_RUST_CORE_HELPERS_H
#define ES_RUST_CORE_HELPERS_H

// The pure helpers of es-core that C++ still calls: texts, vectors, identifiers, loose JSON values,
// XML booleans and the date of a ZIP entry (es-utils/src/core_helpers.rs).

#include "es_rust_text.h"

struct EsJson;

extern "C"
{
	// Texts
	void es_core_hex_string(uint32_t color, void* out, EsAppend append);   // eight uppercase hexadecimal digits
	void es_core_join_texts(EsTexts items, EsText separator, void* out, EsAppend append);
	void es_core_vector_to_comma_string(EsTexts items, void* out, EsAppend append);
	void es_core_comma_string_to_vector(EsText text, void* out, EsAppend append);   // one call for each part
	void es_core_sort_texts(EsTexts items, void* out, EsAppend append);             // one call for each text

	// Vectors of math/Vector2f.cpp, Vector3f.cpp and Vector4f.cpp
	void es_core_vector2_round(const float vector[2], float out[2]);
	void es_core_vector2_lerp(const float start[2], const float end[2], float fraction, float out[2]);
	void es_core_vector2_parse(EsText text, float out[2]);
	void es_core_vector2_to_string(const float vector[2], void* out, EsAppend append);
	void es_core_vector3_round(float* x, float* y, float* z);
	void es_core_vector3_lerp(float startX, float startY, float startZ, float endX, float endY, float endZ, float fraction, float* x,
	    float* y, float* z);
	void es_core_vector4_round(float* x, float* y, float* z, float* w);
	void es_core_vector4_lerp(float startX, float startY, float startZ, float startW, float endX, float endY, float endZ, float endW,
	    float fraction, float* x, float* y, float* z, float* w);
	void es_core_vector4_scale_vector2(float* x, float* y, float* z, float* w, float otherX, float otherY);

	// Randomizer::generateUUID
	void es_core_generate_uuid(void* out, EsAppend append);                        // 36 characters
	void es_core_format_uuid(const uint8_t bytes[16], void* out, EsAppend append);   // with version 4 and variant bits

	// JsonLoose.h. json may be null, as the document of a Value without one
	int32_t es_core_json_small_integer(const EsJson* json, size_t node);
	int32_t es_core_json_loose_integer(const EsJson* json, size_t node);
	void es_core_json_loose_text(const EsJson* json, size_t node, void* out, EsAppend append);

	// XmlNode::booleanAttribute
	bool es_core_xml_boolean(EsText value);   // starts with 1, t, T, y or Y

	// ZipFile.cpp: fields of struct tm from the date and time of DOS
	struct EsDosTimeFields
	{
		int32_t year;     // since 1900
		int32_t month;    // 0 is January
		int32_t day;
		int32_t hour;
		int32_t minute;
		int32_t second;
	};
	EsDosTimeFields es_core_dos_time_fields(uint16_t date, uint16_t time);
}

#endif   // ES_RUST_CORE_HELPERS_H
