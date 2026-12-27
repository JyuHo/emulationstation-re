#pragma once
// The C++ code that es-utils/src/quads.rs replaced: parts of RendererGL3Batch.cpp and RendererGL3Draw.cpp. What was
// drawn is kept in a list.

#include "es_rust.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace OldQuads
{
	const size_t STREAM_RING_VERTICES = 65536;
	const size_t MAX_BATCH_VERTICES = 1024 * 4;

	inline bool samePlace(const EsVertex& a, const EsVertex& b)
	{
		return a.place[0] == b.place[0] && a.place[1] == b.place[1];
	}

	inline bool isDegenerateQuadStrip(const std::vector<EsVertex>& vertices)
	{
		const size_t vertexCount = vertices.size();
		if (vertexCount == 0 || vertexCount % 6 != 0)
			return false;

		for (size_t i = 0; i < vertexCount; i += 6)
		{
			if (!samePlace(vertices[i], vertices[i + 1]) || !samePlace(vertices[i + 4], vertices[i + 5]))
				return false;
		}
		return true;
	}

	struct Batch
	{
		std::vector<EsCorner> vertices;
		std::vector<std::vector<EsCorner>> drawn;

		void flush()
		{
			drawn.push_back(vertices);
			vertices.clear();
		}

		void queueQuads(const float* m, const EsVertex* vertices, size_t quadCount, size_t stride, size_t offset)
		{
			const float m0 = m[0], m1 = m[1], m4 = m[4], m5 = m[5], m12 = m[12], m13 = m[13];
			for (size_t quad = 0; quad < quadCount; ++quad)
			{
				const EsVertex* src = vertices + quad * stride + offset;
				for (size_t i = 0; i < 4; ++i)
				{
					const float x = src[i].place[0];
					const float y = src[i].place[1];
					this->vertices.push_back({ { m0 * x + m4 * y + m12, m1 * x + m5 * y + m13, src[i].place[2], src[i].place[3] }, src[i].color });
				}
				if (this->vertices.size() >= MAX_BATCH_VERTICES)
					flush();
			}
		}

		bool queueStrip(const float* m, const std::vector<EsVertex>& vertices, EsQuadTexture texture)
		{
			if (vertices.empty())
				return false;
			bool batchable = true;
			if (texture == EsQuadTexture::Missing)
				batchable = false;
			else if (texture == EsQuadTexture::Alpha)
				batchable = vertices[0].shader == nullptr;
			else if (texture == EsQuadTexture::Color)
				batchable = vertices[0].shader == nullptr && vertices[0].saturation == 1.0f && vertices[0].cornerRadius == 0.0f;
			if (!batchable)
				return false;

			if (vertices.size() == 4)
			{
				queueQuads(m, vertices.data(), 1, 4, 0);
				return true;
			}
			if (isDegenerateQuadStrip(vertices))
			{
				queueQuads(m, vertices.data(), vertices.size() / 6, 6, 1);
				return true;
			}
			return false;
		}
	};

	inline std::vector<EsCorner> expand(const std::vector<EsCorner>& batched)
	{
		std::vector<EsCorner> result(batched.size() / 4 * 6);
		EsCorner* out = result.data();
		for (size_t quad = 0; quad < batched.size() / 4; ++quad, out += 6)
		{
			const EsCorner* src = &batched[quad * 4];
			out[0] = src[0];
			out[1] = src[1];
			out[2] = src[2];
			out[3] = src[2];
			out[4] = src[1];
			out[5] = src[3];
		}
		return result;
	}

	inline std::vector<uint16_t> indices(size_t quads)
	{
		std::vector<uint16_t> result(quads * 6);
		for (size_t quad = 0; quad < quads; ++quad)
		{
			const uint16_t base = static_cast<uint16_t>(quad * 4);
			uint16_t* out = &result[quad * 6];
			out[0] = base + 0;
			out[1] = base + 1;
			out[2] = base + 2;
			out[3] = base + 2;
			out[4] = base + 1;
			out[5] = base + 3;
		}
		return result;
	}

	inline void outputSize(const std::vector<EsVertex>& vertices, float (&size)[2])
	{
		const EsVertex& last = vertices.back();
		size[0] = last.place[0];
		size[1] = last.place[1];
		if (vertices.size() == 4)
		{
			size[0] -= vertices[0].place[0];
			size[1] -= vertices[0].place[1];
		}
		if (last.place[3] == 1 && vertices[0].place[3] == 0)
			size[1] = -size[1];
	}

	struct Ring
	{
		size_t streamRingCapacity = 0;
		size_t streamRingHead = 0;
		bool orphaned = false;

		void orphan(size_t capacity)
		{
			streamRingCapacity = capacity;
			streamRingHead = 0;
			orphaned = true;
		}

		size_t reserve(size_t vertexCount)
		{
			orphaned = false;
			size_t first = (streamRingHead + 3) & ~static_cast<size_t>(3);
			if (vertexCount > STREAM_RING_VERTICES)
			{
				orphan(vertexCount);
				first = 0;
			}
			else if (streamRingCapacity < STREAM_RING_VERTICES || first + vertexCount > streamRingCapacity)
			{
				orphan(STREAM_RING_VERTICES);
				first = 0;
			}
			streamRingHead = first + vertexCount;
			return first;
		}
	};
}   // namespace OldQuads
