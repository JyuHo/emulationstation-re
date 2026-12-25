#pragma once
#ifndef ES_RUST_JSON_H
#define ES_RUST_JSON_H

// The part of es_rust.h for JSON documents, see utils/JsonDocument.h.

#include "es_rust_text.h"

extern "C"
{
	// JSON documents. A value is named by its number, that lives as long as the document: 0 is the one that
	// contains all the others.
	struct EsJson;

	enum EsJsonKind : uint8_t
	{
		ES_JSON_NULL,
		ES_JSON_BOOL,
		ES_JSON_INTEGER,
		ES_JSON_LARGE,   // a whole number too large for int64_t
		ES_JSON_FLOAT,
		ES_JSON_TEXT,
		ES_JSON_ARRAY,
		ES_JSON_OBJECT
	};

	EsJson* es_json_new();
	EsJson* es_json_parse(EsText text, EsText* error);   // null if it fails
	void es_json_close(EsJson* json);
	EsJsonKind es_json_kind(const EsJson* json, size_t node);
	int64_t es_json_integer(const EsJson* json, size_t node);   // also for a bool
	double es_json_float(const EsJson* json, size_t node);
	EsText es_json_text(const EsJson* json, size_t node);   // valid until the document is changed
	EsText es_json_name(const EsJson* json, size_t node);
	size_t es_json_count(const EsJson* json, size_t node);
	size_t es_json_child(const EsJson* json, size_t node, size_t index);
	size_t es_json_find(const EsJson* json, size_t node, EsText name);   // 0 when it is missing
	size_t es_json_get_or_add(EsJson* json, size_t node, EsText name);
	size_t es_json_push(EsJson* json, size_t node);
	void es_json_set_bool(EsJson* json, size_t node, bool value);
	void es_json_set_integer(EsJson* json, size_t node, int64_t value);
	void es_json_set_text(EsJson* json, size_t node, EsText text);
	void es_json_set_array(EsJson* json, size_t node);
	void es_json_set_object(EsJson* json, size_t node);
	void es_json_to_text(const EsJson* json, size_t node, int32_t indent, void* out, EsAppend append);   // -1: on one line
}

#endif   // ES_RUST_JSON_H
