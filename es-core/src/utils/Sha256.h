#pragma once

#include "es_rust_text.h"

#include <cstddef>
#include <string>

namespace Utils
{
	// SHA-256 (FIPS 180-4), to check what ES downloads against a published hash. Computed by
	// rust/es-utils/src/sha256.rs.
	class Sha256
	{
	public:
		Sha256();

		void update(const void* data, size_t length);
		std::string hexDigest();   // of the data given so far

		static std::string ofString(const std::string& data);
		static std::string ofFile(const std::string& path); // empty if the file cannot be read

	private:
	  EsSha256 mState;
	};
}
