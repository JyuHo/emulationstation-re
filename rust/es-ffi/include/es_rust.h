#pragma once
#ifndef ES_RUST_H
#define ES_RUST_H

// The Rust code of ES, as C++ sees it. Written by hand: keep it in step with rust/es-ffi/src.
// Only the C++ classes that wrap these functions include it.

#include <cstddef>
#include <cstdint>

extern "C"
{
	// The fields belong to Rust; C++ only copies them.
	struct EsMd5
	{
		uint64_t length;
		uint32_t state[4];
		uint8_t buffer[64];
	};

	EsMd5 es_md5_new();
	void es_md5_update(EsMd5* md5, const uint8_t* data, size_t length);
	void es_md5_digest(const EsMd5* md5, uint8_t digest[16]);

	struct EsSha256
	{
		uint64_t length;
		uint32_t state[8];
		uint8_t buffer[64];
	};

	EsSha256 es_sha256_new();
	void es_sha256_update(EsSha256* sha, const uint8_t* data, size_t length);
	void es_sha256_digest(const EsSha256* sha, uint8_t digest[32]);
	bool es_sha256_file(const uint8_t* path, size_t length, uint8_t digest[32]);
}

#endif   // ES_RUST_H
