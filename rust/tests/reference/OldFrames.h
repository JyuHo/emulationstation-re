#pragma once
// The C++ code that es-utils/src/gl/frames.rs replaced: parts of Renderer.cpp, RendererClip.cpp and RendererWindow.cpp.
// It has its own file, because the types of OldGl.h have the names of those that OldGeometry.h uses.

#include "es_rust_gl.h"

namespace OldFrames
{
	// The drawing, that did not know the frames
	class Card
	{
	  public:
		virtual ~Card() = default;
		virtual void bindTexture(uint32_t texture) = 0;
		virtual void drawLines(EsVertices vertices, EsGlBlend blend) = 0;
		virtual void drawStrip(EsVertices vertices, EsGlBlend blend, bool hasChanged) = 0;
		virtual void drawFan(EsVertices vertices, EsGlBlend blend) = 0;
		virtual void drawRectangle(const float place[4], const uint32_t colors[2], float border, float radius) = 0;
		virtual void setProjection(const float matrix[16]) = 0;
		virtual void setMatrix(const float matrix[16]) = 0;
		virtual void setViewport(EsRect place) = 0;
		virtual void setScissor(EsRect place) = 0;
		virtual void setStencil(EsVertices vertices) = 0;
		virtual void disableStencil() = 0;
		virtual uint32_t applyEffect() = 0;
	};
	extern Card* card;

	bool begin(bool hasChanged, int frame);
	bool end(bool hasChanged);
	bool isProbing();
	void show(int frame);

	void setScreen(const EsScreen& screen);
	void updateProjection();
	void updateMargins();
	void pushClip(EsRect part);
	bool popClip();
	bool isVisible(const float place[4]);

	void bindTexture(uint32_t texture);
	void drawLines(EsVertices vertices, EsGlBlend blend);
	void drawStrip(EsVertices vertices, EsGlBlend blend, bool hasChanged);
	void drawFan(EsVertices vertices, EsGlBlend blend);
	void drawRectangle(const float place[4], const uint32_t colors[2], float border, float radius);
	void drawRect(const float place[4], const uint32_t colors[2], bool isHorizontal, EsGlBlend blend);
	void drawRoundRect(const float place[4], float radius, uint32_t color, EsGlBlend blend);
	void enableRoundCornerStencil(const float place[4], float radius);
	void disableStencil();
	void setMatrix(const float matrix[16]);
	uint32_t applyEffect();
}   // namespace OldFrames
