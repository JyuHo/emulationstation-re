#include "utils/Sha256.h"

#include "utils/HexDigest.h"

namespace Utils
{
	Sha256::Sha256()
	    : mState(es_sha256_new())
	{
	}

	void Sha256::update(const void* data, size_t length)
	{
		es_sha256_update(&mState, static_cast<const uint8_t*>(data), length);
	}

	std::string Sha256::hexDigest()
	{
		uint8_t digest[32];
		es_sha256_digest(&mState, digest);
		return Utils::hexDigest(digest);
	}

	std::string Sha256::ofString(const std::string& data)
	{
		Sha256 sha;
		sha.update(data.data(), data.size());
		return sha.hexDigest();
	}

	std::string Sha256::ofFile(const std::string& path)
	{
		uint8_t digest[32];
		if (!es_sha256_file(reinterpret_cast<const uint8_t*>(path.data()), path.size(), digest))
			return "";

		return Utils::hexDigest(digest);
	}
}   // namespace Utils
