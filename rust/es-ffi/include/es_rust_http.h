#pragma once
#ifndef ES_RUST_HTTP_H
#define ES_RUST_HTTP_H

// Part of es_rust.h: the web requests (es-utils/src/http.rs and es-ffi/src/http.rs).

#include "es_rust_text.h"

struct EsHttpRequest;

extern "C"
{
	struct EsHttpOptions
	{
		EsText file;      // where to write the answer, or empty to keep it in memory
		EsTexts headers;
		EsText content;   // sent with POST, unless it is empty
		EsText agent;
		EsText cookies;   // their file, or empty
		int64_t connectTimeout;   // in milliseconds
		bool isVerified;     // the certificate of the server
		bool isCompressed;   // asks for a compressed answer
		bool isQuiet;        // the errors are expected
		bool useCache;       // of the files that exist
	};
	// Tells an error to the log. The text is only valid during the call
	typedef void (*EsHttpTell)(bool isQuiet, int32_t status, EsText error);

	// Starts a request, that must be given to es_http_close
	EsHttpRequest* es_http_open(EsText url, const EsHttpOptions* options, EsHttpTell tell);
	void es_http_close(EsHttpRequest* request);
	int32_t es_http_status(const EsHttpRequest* request, EsHttpTell tell);   // moves all the requests
	int32_t es_http_percent(const EsHttpRequest* request);
	int64_t es_http_position(const EsHttpRequest* request);
	void es_http_content(const EsHttpRequest* request, void* out, EsAppend append);
	void es_http_error(const EsHttpRequest* request, void* out, EsAppend append);
	void es_http_header(const EsHttpRequest* request, EsText name, void* out, EsAppend append);
	void es_http_encode(EsText text, void* out, EsAppend append);
	void es_http_base64(EsText text, void* out, EsAppend append);
}

#endif   // ES_RUST_HTTP_H
