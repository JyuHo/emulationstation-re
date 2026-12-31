#pragma once
#ifndef ES_RUST_ROMM_CLIENT_H
#define ES_RUST_ROMM_CLIENT_H

#include "es_rust_romm_page.h"

// The client of a RomM server (es-utils, romm_client.rs)
extern "C"
{
	void es_romm_address(EsText server, EsText path, void* out, EsAppend append);

	// The parts of a multipart/form-data request
	void es_romm_form_field(EsText boundary, EsText name, EsText value, EsText contentType, void* out, EsAppend append);
	void es_romm_form_file(EsText boundary, EsText name, EsText file, EsText content, void* out, EsAppend append);

	enum class EsRommLook : uint8_t
	{
		Still,
		Moved,
		TooLong,
	};
	struct EsRommWatch   // only read and changed in Rust
	{
		int64_t started;
		int64_t moved;
		int64_t position;
		int32_t limit;
		bool isStall;
	};
	EsRommWatch es_romm_watch(int64_t now, int32_t limit, bool isStall);   // now in milliseconds, limit in seconds: without a new byte if isStall
	EsRommLook es_romm_look(EsRommWatch* watch, int64_t now, int64_t position);

	void es_romm_error(int32_t status, EsText body, void* out, EsAppend append);   // what the server says of it
	bool es_romm_version(EsText body, void* out, EsAppend append);   // whether the server can pair a device from its own page

	void es_romm_pairing_request(EsText device, EsText name, EsText version, void* out, EsAppend append);
	void es_romm_device_token_request(EsText deviceCode, void* out, EsAppend append);
	void es_romm_code_exchange_request(EsText code, void* out, EsAppend append);
	struct EsRommInvitation
	{
		EsText deviceCode;
		EsText userCode;
		EsText page;      // without the code
		EsText address;   // with the code
		int32_t interval;   // in seconds
		int32_t expiresIn;
	};
	bool es_romm_invitation(EsText server, EsText body, void* out, void (*set)(void* out, const EsRommInvitation* invitation));   // false if it cannot be read; a code that is missing is empty
	struct EsRommToken
	{
		EsText token;
		EsText expiresAt;
		EsText device;
		EsText scopes;   // between commas
	};
	bool es_romm_token(EsText body, bool isExchanged, void* out, void (*set)(void* out, const EsRommToken* token));   // false if there is none
	EsRommAnswer es_romm_refusal(int32_t status, EsText detail);   // detail: what es_romm_error gives
	void es_romm_user_name(EsText body, void* out, EsAppend append);
	void es_romm_exchange_error(int32_t status, EsText detail, void* out, EsAppend append);
}

#endif   // ES_RUST_ROMM_CLIENT_H
