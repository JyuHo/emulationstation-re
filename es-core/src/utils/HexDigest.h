#pragma once
#ifndef ES_CORE_UTILS_HEX_DIGEST_H
#define ES_CORE_UTILS_HEX_DIGEST_H

#include <cstddef>
#include <cstdint>
#include <string>

namespace Utils
{
	// The bytes of a hash as lowercase hexadecimal.
	template <size_t N>
	std::string hexDigest(const uint8_t (&digest)[N])
	{
		const char* digits = "0123456789abcdef";

		std::string hex;
		hex.reserve(N * 2);
		for (const uint8_t byte : digest)
		{
			hex += digits[byte >> 4];
			hex += digits[byte & 0x0F];
		}

		return hex;
	}
}   // namespace Utils

#endif   // ES_CORE_UTILS_HEX_DIGEST_H
