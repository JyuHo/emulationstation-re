#include "RendererGL3Internal.h"

#include "Log.h"

#include <algorithm>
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

		static_assert(sizeof(GpuVertex) == sizeof(EsCorner) && offsetof(GpuVertex, col) == offsetof(EsCorner, color));

		EsCorner* toRust(GpuVertex* corners)
		{
			return reinterpret_cast<EsCorner*>(corners);
		}

		void orphanStreamRing()
		{
			GL3_CALL(glBufferData(GL_ARRAY_BUFFER, streamRing.capacity * sizeof(GpuVertex), nullptr, GL_STREAM_DRAW));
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

			bool isNew = false;
			const size_t first = es_stream_reserve(&streamRing, vertexCount, &isNew);
			if (isNew)
				orphanStreamRing();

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
			es_quads_indices(static_cast<uint16_t>(STREAM_RING_QUADS), indices.data());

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
		    { es_corners_pack(toRust(vertices, vertexCount), toRust(out)); });

		if (range.valid && updateLastRange)
			lastStreamRange = range;

		return range;
	}

	void setupVertexBuffer()
	{
		GL3_CALL(glGenBuffers(1, &vertexBuffer));
		GL3_CALL(glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer));

		streamBufferGeneration = 1;
		streamRing = {};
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
		if (quadBatch.kind == EsQuadTexture::Color)
			program = &shaderProgramColorTextureFast;
		else if (quadBatch.kind == EsQuadTexture::Alpha)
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
			    { es_quads_triangles({ reinterpret_cast<const EsCorner*>(batched), quadCount * 4 }, toRust(out)); });

			drawStreamRange(GL_TRIANGLES, range, quadBatch.sourceBlend, quadBatch.destinationBlend);
		}

		if (quadCount == 1)
			++performanceCounters.singleQuadFlushes;

		++performanceCounters.batchFlushes;
		quadBatch.vertices.clear();
		quadBatch.active = false;
	}

	static EsQuadTexture boundTextureKind()
	{
		if (boundTexture == 0)
			return EsQuadTexture::None;
		if (boundTextureInfo == nullptr)
			return EsQuadTexture::Missing;
		return isAlphaTexture(boundTextureInfo->type) ? EsQuadTexture::Alpha : EsQuadTexture::Color;
	}

	bool queueStrip(const Vertex* vertices, const size_t vertexCount, const Blend::Factor source, const Blend::Factor destination)
	{
		const EsQuadTexture kind = boundTextureKind();
		EsQuads quads = es_quads_waiting(toRust(vertices, vertexCount), kind);
		if (quads.count == 0)
			return false;

		if (quadBatch.active && (quadBatch.texture != boundTexture || quadBatch.sourceBlend != source || quadBatch.destinationBlend != destination || quadBatch.kind != kind))
			flushQuadBatch();

		performanceCounters.submittedQuads += quads.count;

		// As many as the batch can take each time
		for (size_t left = quads.count; left > 0; left -= quads.count)
		{
			quadBatch.texture = boundTexture;
			quadBatch.sourceBlend = source;
			quadBatch.destinationBlend = destination;
			quadBatch.kind = kind;
			quadBatch.active = true;

			const size_t base = quadBatch.vertices.size();
			quads.count = std::min(left, (MAX_BATCH_VERTICES - base) / 4);
			quadBatch.vertices.resize(base + quads.count * 4);
			es_quads_put(reinterpret_cast<const float*>(&worldViewMatrix), toRust(vertices, quads.count * quads.step), quads, toRust(&quadBatch.vertices[base]));
			vertices += quads.count * quads.step;

			if (quadBatch.vertices.size() >= MAX_BATCH_VERTICES)
				flushQuadBatch();
		}

		// The caller's most recent strip now lives in the batch, so the
		// verticesChanged == false reuse path must not replay an older upload.
		lastStreamRange.valid = false;
		return true;
	}
}   // namespace Renderer
