#include "RendererGL3Internal.h"

#include "Log.h"

#include <cstring>
#include <limits>
#include <vector>

namespace Renderer
{
	namespace
	{
		const size_t STREAM_RING_VERTICES = 65536;
		const size_t STREAM_RING_QUADS = STREAM_RING_VERTICES / 4;
		const size_t MAX_BATCH_QUADS = 1024;
		const size_t MAX_BATCH_VERTICES = MAX_BATCH_QUADS * 4;

		void packVertex(GpuVertex& packed, const Vertex& vertex)
		{
			packed.x = vertex.pos.x();
			packed.y = vertex.pos.y();
			packed.u = vertex.tex.x();
			packed.v = vertex.tex.y();
			packed.col = vertex.col;
		}

		void orphanStreamRing(const size_t capacity)
		{
			GL3_CALL(glBufferData(GL_ARRAY_BUFFER, capacity * sizeof(GpuVertex), nullptr, GL_STREAM_DRAW));
			streamRingCapacity = capacity;
			streamRingHead = 0;
			++streamBufferGeneration;
			++performanceCounters.streamOrphans;
		}

		// Reserves ring storage and lets fill() write it, directly into mapped memory
		// when possible; ranges start on a multiple of four for the index buffer.
		template <typename Fill>
		StreamRange streamVertices(const size_t vertexCount, Fill fill)
		{
			static_assert(sizeof(GpuVertex) == 20, "GLES3 packed vertex must remain 20 bytes");

			StreamRange range;
			if (vertexCount == 0 || vertexBuffer == 0)
				return range;

			if (vertexCount > static_cast<size_t>(std::numeric_limits<GLsizei>::max()) / sizeof(GpuVertex))
				return range;

			GL3_CALL(glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer));

			size_t first = (streamRingHead + 3) & ~static_cast<size_t>(3);
			if (vertexCount > STREAM_RING_VERTICES)
			{
				// Oversized one-off: dedicated storage, marked full so the next upload
				// restores the regular ring.
				orphanStreamRing(vertexCount);
				first = 0;
			}
			else if (streamRingCapacity < STREAM_RING_VERTICES || first + vertexCount > streamRingCapacity)
			{
				orphanStreamRing(STREAM_RING_VERTICES);
				first = 0;
			}

			const GLintptr offset = static_cast<GLintptr>(first * sizeof(GpuVertex));
			const GLsizeiptr size = static_cast<GLsizeiptr>(vertexCount * sizeof(GpuVertex));

			bool written = false;
			if (streamRingMapSupported)
			{
				void* mapped = glMapBufferRange(GL_ARRAY_BUFFER, offset, size,
				    GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_RANGE_BIT | GL_MAP_UNSYNCHRONIZED_BIT);
				if (mapped != nullptr)
				{
					fill(static_cast<GpuVertex*>(mapped));
					written = glUnmapBuffer(GL_ARRAY_BUFFER) == GL_TRUE;
				}
				else
				{
					while (glGetError() != GL_NO_ERROR)
						;
					LOG(LogWarning) << "OpenGL ES 3.0 stream buffer mapping failed; using glBufferSubData";
					streamRingMapSupported = false;
				}
			}

			if (!written)
			{
				packedScratch.resize(vertexCount);
				fill(packedScratch.data());
				GL3_CALL(glBufferSubData(GL_ARRAY_BUFFER, offset, size, packedScratch.data()));
			}

			streamRingHead = first + vertexCount;

			range.first = static_cast<GLint>(first);
			range.vertexCount = static_cast<GLsizei>(vertexCount);
			range.generation = streamBufferGeneration;
			range.valid = true;
			return range;
		}

		void setupQuadIndexBuffer()
		{
			// One entry per ring quad slot; batches offset into this buffer.
			std::vector<GLushort> indices(STREAM_RING_QUADS * 6);
			for (size_t quad = 0; quad < STREAM_RING_QUADS; ++quad)
			{
				const GLushort base = static_cast<GLushort>(quad * 4);
				GLushort* out = &indices[quad * 6];

				out[0] = base + 0;
				out[1] = base + 1;
				out[2] = base + 2;
				out[3] = base + 2;
				out[4] = base + 1;
				out[5] = base + 3;
			}

			GL3_CALL(glGenBuffers(1, &quadIndexBuffer));
			if (quadIndexBuffer == 0)
			{
				LOG(LogWarning) << "Unable to create the OpenGL ES quad index buffer; falling back to expanded quad batching";
				return;
			}

			GL3_CALL(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, quadIndexBuffer));

			while (glGetError() != GL_NO_ERROR)
				;
			glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(GLushort), indices.data(), GL_STATIC_DRAW);
			if (glGetError() != GL_NO_ERROR)
			{
				LOG(LogWarning) << "Unable to upload the OpenGL ES quad index buffer; falling back to expanded quad batching";
				GL3_CALL(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
				GL3_CALL(glDeleteBuffers(1, &quadIndexBuffer));
				quadIndexBuffer = 0;
				return;
			}

			GL3_CALL(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
		}
	}   // namespace

	StreamRange uploadVertices(const Vertex* vertices, const size_t vertexCount, const bool updateLastRange)
	{
		if (vertices == nullptr || vertexCount == 0)
			return StreamRange();

		const StreamRange range = streamVertices(vertexCount, [vertices, vertexCount](GpuVertex* out)
		    {
			for (size_t i = 0; i < vertexCount; ++i)
				packVertex(out[i], vertices[i]); });

		if (range.valid && updateLastRange)
			lastStreamRange = range;

		return range;
	}

	void setupVertexBuffer()
	{
		GL3_CALL(glGenBuffers(1, &vertexBuffer));
		GL3_CALL(glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer));

		streamBufferGeneration = 1;
		streamRingCapacity = 0;
		streamRingHead = 0;
		streamRingMapSupported = true;
		lastStreamRange = StreamRange();
		quadBatch = QuadBatch();
		performanceCounters = GLES30PerformanceCounters();

		quadBatch.vertices.reserve(MAX_BATCH_VERTICES);
		packedScratch.reserve(MAX_BATCH_QUADS * 6);

		setupQuadIndexBuffer();

	}   // setupVertexBuffer

	void flushQuadBatch()
	{
		if (!quadBatch.active || quadBatch.vertices.empty())
			return;

		ShaderProgram* program = &shaderProgramColorNoTexture;
		if (quadBatch.shader == QuadBatchShader::COLOR_TEXTURE)
			program = &shaderProgramColorTextureFast;
		else if (quadBatch.shader == QuadBatchShader::ALPHA_TEXTURE)
			program = &shaderProgramAlpha;

		// Vertices are already in world space.
		useProgram(program, projectionMatrix);

		const GpuVertex* batched = quadBatch.vertices.data();
		const size_t quadCount = quadBatch.vertices.size() / 4;

		if (quadIndexBuffer != 0)
		{
			const StreamRange range = streamVertices(quadCount * 4, [batched, quadCount](GpuVertex* out)
			    { memcpy(out, batched, quadCount * 4 * sizeof(GpuVertex)); });

			if (range.valid)
			{
				const size_t indexOffset = static_cast<size_t>(range.first / 4) * 6 * sizeof(GLushort);
				applyBlendFactors(quadBatch.sourceBlend, quadBatch.destinationBlend);
				GL3_CALL(glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(quadCount * 6),
				    GL_UNSIGNED_SHORT, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(indexOffset))));   // NOLINT(performance-no-int-to-ptr)
				++performanceCounters.drawCalls;
				++performanceCounters.indexedFlushes;
			}
		}
		else
		{
			const StreamRange range = streamVertices(quadCount * 6, [batched, quadCount](GpuVertex* out)
			    {
				for (size_t quad = 0; quad < quadCount; ++quad, out += 6)
				{
					const GpuVertex* src = batched + quad * 4;
					out[0] = src[0];
					out[1] = src[1];
					out[2] = src[2];
					out[3] = src[2];
					out[4] = src[1];
					out[5] = src[3];
				} });

			drawStreamRange(GL_TRIANGLES, range, quadBatch.sourceBlend, quadBatch.destinationBlend);
		}

		if (quadCount == 1)
			++performanceCounters.singleQuadFlushes;

		++performanceCounters.batchFlushes;
		quadBatch.vertices.clear();
		quadBatch.active = false;
	}

	// Queues quadCount quads read from vertices[quad * stride + offset .. + 3].
	void queueQuads(const Vertex* vertices, const size_t quadCount, const size_t stride, const size_t offset,
	    const Blend::Factor source, const Blend::Factor destination, const QuadBatchShader shader)
	{
		if (quadBatch.active && (quadBatch.texture != boundTexture || quadBatch.sourceBlend != source || quadBatch.destinationBlend != destination || quadBatch.shader != shader))
			flushQuadBatch();

		const float* m = reinterpret_cast<const float*>(&worldViewMatrix);
		const float m0 = m[0], m1 = m[1], m4 = m[4], m5 = m[5], m12 = m[12], m13 = m[13];

		for (size_t quad = 0; quad < quadCount; ++quad)
		{
			if (!quadBatch.active)
			{
				quadBatch.texture = boundTexture;
				quadBatch.sourceBlend = source;
				quadBatch.destinationBlend = destination;
				quadBatch.shader = shader;
				quadBatch.active = true;
			}

			const size_t base = quadBatch.vertices.size();
			quadBatch.vertices.resize(base + 4);
			GpuVertex* out = &quadBatch.vertices[base];
			const Vertex* src = vertices + quad * stride + offset;

			for (size_t i = 0; i < 4; ++i)
			{
				const float x = src[i].pos.x();
				const float y = src[i].pos.y();
				out[i].x = m0 * x + m4 * y + m12;
				out[i].y = m1 * x + m5 * y + m13;
				out[i].u = src[i].tex.x();
				out[i].v = src[i].tex.y();
				out[i].col = src[i].col;
			}

			if (quadBatch.vertices.size() >= MAX_BATCH_VERTICES)
				flushQuadBatch();
		}

		performanceCounters.submittedQuads += quadCount;

		// The caller's most recent strip now lives in the batch, so the
		// verticesChanged == false reuse path must not replay an older upload.
		lastStreamRange.valid = false;
	}

	// Text and nine-patches submit quads as one strip joined by degenerate
	// vertices: [v1, v1, v2, v3, v4, v4] per quad. Those strips rasterize exactly
	// like independent quads (v1, v2, v3, v4).
	bool isDegenerateQuadStrip(const Vertex* vertices, const size_t vertexCount)
	{
		if (vertexCount == 0 || vertexCount % 6 != 0)
			return false;

		for (size_t i = 0; i < vertexCount; i += 6)
		{
			if (!(vertices[i].pos == vertices[i + 1].pos) || !(vertices[i + 4].pos == vertices[i + 5].pos))
				return false;
		}

		return true;
	}
}   // namespace Renderer
