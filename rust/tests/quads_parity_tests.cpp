// Compares the rectangles sent to the graphics card, in Rust, with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldQuads.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <random>
#include <string>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	float number()
	{
		static const float NUMBERS[] = { 0.0f, -0.0f, 1.0f, 0.5f, 1280.0f };
		return below(2) == 0 ? NUMBERS[below(std::size(NUMBERS))] : static_cast<float>(below(100000) - 5000) / 77.0f;
	}

	EsVertex corner()
	{
		static const int shader = 0;
		return { { number(), number(), number(), number() }, static_cast<uint32_t>(generator()),
			below(8) == 0 ? number() : 1.0f, below(8) == 0 ? number() : 0.0f, below(8) == 0 ? &shader : nullptr };
	}

	// Most often what can be drawn with others
	std::vector<EsVertex> strip()
	{
		std::vector<EsVertex> vertices;
		if (below(3) == 0)
		{
			for (int i = below(4) == 0 ? below(14) : 4; i > 0; --i)
				vertices.push_back(corner());
			return vertices;
		}

		for (int quads = below(50) == 0 ? below(3000) : below(20); quads >= 0; --quads)
		{
			const EsVertex quad[4] = { corner(), corner(), corner(), corner() };
			vertices.insert(vertices.end(), { quad[0], quad[0], quad[1], quad[2], quad[3], quad[3] });
		}
		if (below(8) == 0)
			vertices[below(static_cast<int>(vertices.size()))] = corner();
		if (below(20) == 0)
			vertices.pop_back();
		return vertices;
	}

	bool same(const std::vector<EsCorner>& a, const std::vector<EsCorner>& b)
	{
		return a.size() == b.size() && (a.empty() || memcmp(a.data(), b.data(), a.size() * sizeof(EsCorner)) == 0);
	}

	// As RendererGL3Batch.cpp does it
	bool queueStrip(OldQuads::Batch& batch, const float (&matrix)[16], const std::vector<EsVertex>& strip, EsQuadTexture texture)
	{
		EsQuads quads = es_quads_waiting({ strip.data(), strip.size() }, texture);
		const EsVertex* vertices = strip.data();
		const bool waits = quads.count > 0;
		for (size_t left = quads.count; left > 0; left -= quads.count)
		{
			const size_t base = batch.vertices.size();
			quads.count = std::min(left, (OldQuads::MAX_BATCH_VERTICES - base) / 4);
			batch.vertices.resize(base + quads.count * 4);
			es_quads_put(matrix, { vertices, quads.count * quads.step }, quads, &batch.vertices[base]);
			vertices += quads.count * quads.step;
			if (batch.vertices.size() >= OldQuads::MAX_BATCH_VERTICES)
				batch.flush();
		}
		return waits;
	}

	void checkFrame()
	{
		OldQuads::Batch old, now;
		float matrix[16];
		for (float& value : matrix)
			value = number();

		for (int i = below(12); i >= 0; --i)
		{
			const auto vertices = strip();
			const auto texture = static_cast<EsQuadTexture>(below(4));
			check(old.queueStrip(matrix, vertices, texture) == queueStrip(now, matrix, vertices, texture), "strip of " + std::to_string(vertices.size()));

			if (vertices.empty())
				continue;

			float before[2], after[2];
			OldQuads::outputSize(vertices, before);
			es_corners_size({ vertices.data(), vertices.size() }, &after);
			check(memcmp(before, after, sizeof(before)) == 0, "size");

			std::vector<EsCorner> packed(vertices.size());
			es_corners_pack({ vertices.data(), vertices.size() }, packed.data());
			for (size_t corner = 0; corner < vertices.size(); ++corner)
				check(memcmp(&packed[corner], &vertices[corner], sizeof(EsCorner)) == 0, "corner");
		}

		old.flush();
		now.flush();
		check(old.drawn.size() == now.drawn.size() && std::equal(old.drawn.begin(), old.drawn.end(), now.drawn.begin(), same), "rectangles");

		std::vector<EsCorner> triangles(now.drawn[0].size() / 4 * 6);
		es_quads_triangles({ now.drawn[0].data(), now.drawn[0].size() }, triangles.data());
		check(same(OldQuads::expand(old.drawn[0]), triangles), "triangles");
	}

	void checkMemory()
	{
		OldQuads::Ring old;
		EsStream stream = { 0, 0 };
		for (int i = 0; i < 200; ++i)
		{
			static const int COUNTS[] = { 1, 4, 65535, 65536, 65537, 65540, 32768 };
			const size_t count = below(12) == 0 ? COUNTS[below(std::size(COUNTS))] : 1 + below(6000);
			bool isNew = false;
			const size_t before = old.reserve(count);
			const size_t after = es_stream_reserve(&stream, count, &isNew);
			check(before == after && isNew == old.orphaned && stream.capacity == old.streamRingCapacity, "memory for " + std::to_string(count));
		}
	}
}   // namespace

int main()
{
	std::vector<uint16_t> indices(16384 * 6);
	es_quads_indices(16384, indices.data());
	check(indices == OldQuads::indices(16384), "indices");

	for (int i = 0; i < 20000; ++i)
		checkFrame();
	for (int i = 0; i < 1000; ++i)
		checkMemory();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
