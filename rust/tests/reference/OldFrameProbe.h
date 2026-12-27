#pragma once
// The C++ code that es-utils/src/frame_probe.rs replaced: a part of Renderer.cpp.

#include "es_rust.h"

#include <cstdint>
#include <cstring>

namespace OldFrameProbe
{
	inline bool probing = false;
	inline bool probeDirty = false;
	inline uint64_t probeHash = 0;
	inline uint64_t presentedHash = 0;
	inline int presentedFrame = -1;

	constexpr uint64_t HASH_SEED = 0xcbf29ce484222325ull;
	constexpr uint64_t HASH_PRIME = 0x100000001b3ull;

	inline void hashWord(uint64_t value)
	{
		probeHash = (probeHash ^ value) * HASH_PRIME;
	}

	inline void hashFloat(float value)
	{
		uint32_t bits;
		std::memcpy(&bits, &value, sizeof(bits));
		hashWord(bits);
	}

	inline void hashOp(uint32_t op, uint64_t arg0 = 0, uint64_t arg1 = 0)
	{
		hashWord(static_cast<uint64_t>(op));
		hashWord(arg0);
		hashWord(arg1);
	}

	inline void hashVertices(const EsVertex* vertices, const unsigned int count)
	{
		hashWord(count);
		for (unsigned int i = 0; i < count; ++i)
		{
			const EsVertex& v = vertices[i];
			hashFloat(v.place[0]);
			hashFloat(v.place[1]);
			hashFloat(v.place[2]);
			hashFloat(v.place[3]);
			hashWord(v.color);
			hashFloat(v.saturation);
			hashFloat(v.cornerRadius);
		}
	}

	inline bool beginFrameProbe(bool frameInvalidated, int currentFrame)
	{
		probeHash = HASH_SEED;
		probeDirty = frameInvalidated || currentFrame != presentedFrame;

		probing = !probeDirty;
		return !probeDirty;
	}

	inline bool endFrameProbe(bool frameInvalidated)
	{
		probing = false;
		const bool dirty = frameInvalidated || probeDirty || probeHash != presentedHash;
		presentedHash = probeHash;
		return dirty;
	}
}   // namespace OldFrameProbe
