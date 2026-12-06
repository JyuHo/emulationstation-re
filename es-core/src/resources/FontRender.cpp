#include "resources/Font.h"

#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "math/Misc.h"
#include "LocaleES.h"

#include "ResourceManager.h"
#include "TextureResource.h"
#include "Settings.h"
#include "ImageIO.h"
#include <algorithm>
#include "math/Transform4x4f.h"

#ifdef HAVE_FRIBIDI
#include <fribidi.h>
#endif

#ifdef HAVE_HARFBUZZ
#include <hb.h>
#include <hb-ft.h>
#endif

#include "resources/FontInternal.h"

void Font::renderTextCacheEx(TextCache* cache, const Transform4x4f& parentTrans, unsigned int mGlowSize, unsigned int mGlowColor, Vector2f& mGlowOffset, unsigned char mOpacity)
{
	if ((mGlowColor & 0xFFu) != 0u && mGlowSize > 0)
	{
		const bool shadow = mGlowOffset != Vector2f::Zero();
		const unsigned int glowColor = (mGlowColor & 0xFFFFFF00u) |
		    (unsigned char)((mGlowColor & 0xFFu) * (mOpacity / 255.0f));

		Renderer::ShaderInfo outlineShader;
		outlineShader.path = ":/shaders/text-outline.glsl";
		// A shadow is a translated copy of the glyphs; shifting UVs inside the
		// atlas would sample the neighbouring glyph instead. The shader is only
		// used for a centred outline, and for the solid shadow with radius 0.
		outlineShader.parameters["outlineSize"] = shadow ? "0" : std::to_string(std::min((int)mGlowSize, GLYPH_PADDING));
		outlineShader.parameters["outlineColor"] = Utils::String::toHexString(glowColor);
		outlineShader.parameters["shadowColor"] = Utils::String::toHexString(glowColor);
		outlineShader.parameters["shadowOffset"] = "0 0";

		Transform4x4f glowTrans = parentTrans;
		if (shadow)
			glowTrans.translate(mGlowOffset.x(), mGlowOffset.y());
		if (!Settings::getInstance()->getBool("TextSubpixel"))
			glowTrans.round();
		Renderer::setMatrix(glowTrans);

		// One pass over the glyph textures replaces the old 4..8N+1 full text
		// draws for an outline, and one translated draw handles a shadow.
		int tex = -1;
		for (auto& vertex : cache->vertexLists)
		{
			if (vertex.textureIdPtr == nullptr || *vertex.textureIdPtr == 0)
				continue;

			if (tex != (int)*vertex.textureIdPtr)
			{
				tex = *vertex.textureIdPtr;
				Renderer::bindTexture(tex);
			}

			vertex.verts[0].customShader = &outlineShader;
			Renderer::drawTriangleStrips(vertex.verts.data(), (unsigned int)vertex.verts.size(),
			    Renderer::Blend::SRC_ALPHA, Renderer::Blend::ONE_MINUS_SRC_ALPHA, true);
			vertex.verts[0].customShader = nullptr;
		}
	}

	auto trans = parentTrans;
	if (!Settings::getInstance()->getBool("TextSubpixel"))
		trans.round();
	Renderer::setMatrix(trans);
	renderTextCache(cache);
}

void Font::renderTextCache(TextCache* cache, bool verticesChanged)
{
	if (cache == nullptr)
	{
		LOG(LogError) << "Attempted to draw nullptr TextCache!";
		return;
	}

	int tex = -1;

	for (auto& vertex : cache->vertexLists)
	{
		if (vertex.textureIdPtr == nullptr)
			continue;

		if (tex != (int)*vertex.textureIdPtr)
		{
			tex = *vertex.textureIdPtr;
			Renderer::bindTexture(tex);
		}

		if (tex != 0)
		{
			vertex.verts[0].customShader = cache->customShader.path.empty() ? nullptr : &cache->customShader;
			Renderer::drawTriangleStrips(&vertex.verts[0], vertex.verts.size(), Renderer::Blend::SRC_ALPHA, Renderer::Blend::ONE_MINUS_SRC_ALPHA, cache->vertexLists.size() > 1 || verticesChanged);
			vertex.verts[0].customShader = nullptr;
		}
	}

	if (cache->renderingGlow || !verticesChanged)
		return;

	for (auto sub : cache->imageSubstitutes)
	{
		if (sub.texture && sub.texture->bind())
		{
			if (Settings::DebugImage())
				Renderer::drawRect(
				    sub.vertex[0].pos.x(),
				    sub.vertex[0].pos.y(),
				    sub.vertex[3].pos.x() - sub.vertex[0].pos.x(),
				    sub.vertex[3].pos.x() - sub.vertex[0].pos.x(),
				    0xFF000033, 0xFF000033);

			Renderer::drawTriangleStrips(&sub.vertex[0], 4);
		}
	}
}

void Font::renderGradientTextCache(TextCache* cache, unsigned int colorTop, unsigned int colorBottom, bool horz)
{
	if (cache == nullptr)
	{
		LOG(LogError) << "Attempted to draw nullptr TextCache!";
		return;
	}

	for (auto it = cache->vertexLists.cbegin(); it != cache->vertexLists.cend(); it++)
	{
		if (*it->textureIdPtr == 0)
			continue;

		std::vector<Renderer::Vertex> vxs;
		vxs.resize(it->verts.size());

		float maxY = -1;

		for (int i = 0; i < (int)it->verts.size(); i += 6)
			if (maxY == -1 || maxY < it->verts[i + 2].pos.y())
				maxY = it->verts[i + 2].pos.y();

		for (int i = 0; i < (int)it->verts.size(); i += 6)
		{
			float topOffset = it->verts[i + 1].pos.y();
			float bottomOffset = it->verts[i + 2].pos.y();

			float topPercent = (maxY == 0 ? 1.0 : topOffset / maxY);
			float bottomPercent = (maxY == 0 ? 1.0 : bottomOffset / maxY);

			const unsigned int colorT = Renderer::mixColors(colorTop, colorBottom, topPercent);
			const unsigned int colorB = Renderer::mixColors(colorTop, colorBottom, bottomPercent);

			vxs[i + 1] = it->verts[i + 1];
			vxs[i + 1].col = colorT;

			vxs[i + 2] = it->verts[i + 2];
			vxs[i + 2].col = colorB;

			vxs[i + 3] = it->verts[i + 3];
			vxs[i + 3].col = colorT;

			vxs[i + 4] = it->verts[i + 4];
			vxs[i + 4].col = colorB;

			// make duplicates of first and last vertex so this can be rendered as a triangle strip
			vxs[i + 0] = vxs[i + 1];
			vxs[i + 5] = vxs[i + 4];
		}

		Renderer::bindTexture(*it->textureIdPtr);
		Renderer::drawTriangleStrips(&vxs[0], vxs.size());
	}
}
