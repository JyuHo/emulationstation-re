#include "md5.h"

#include "utils/HexDigest.h"

MD5::MD5()
    : mState(es_md5_new()), mDigest{}, mFinalized(false)
{
}

MD5::MD5(const std::string& text)
    : MD5()
{
	es_md5_update(&mState, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	finalize();
}

MD5::MD5(char* input, long length)
    : MD5()
{
	update(input, static_cast<size_type>(length));
	finalize();
}

void MD5::update(const unsigned char* data, size_type length)
{
	es_md5_update(&mState, data, length);
}

void MD5::update(const char* data, size_type length)
{
	update(reinterpret_cast<const unsigned char*>(data), length);
}

MD5& MD5::finalize()
{
	if (!mFinalized)
	{
		es_md5_digest(&mState, mDigest);
		mFinalized = true;
	}

	return *this;
}

std::string MD5::hexdigest() const
{
	return mFinalized ? Utils::hexDigest(mDigest) : "";
}

std::ostream& operator<<(std::ostream& out, const MD5& md5)
{
	return out << md5.hexdigest();
}

std::string md5(const std::string& str)
{
	return MD5(str).hexdigest();
}
