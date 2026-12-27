#include "components/RustPicture.h"

#include "es_rust_widget.h"

#include <utility>

void RustPicture::draw(const EsWidgetVertex* vertices, const EsPictureLook& look, Renderer::ShaderInfo& shader)
{
	Renderer::Vertex corners[4];
	for (int i = 0; i < 4; ++i)
	{
		const EsWidgetVertex& vertex = vertices[i];
		corners[i] = { { vertex.place[0], vertex.place[1] }, { vertex.texture[0], vertex.texture[1] }, Renderer::convertColor(vertex.color) };
	}
	corners[0].saturation = look.saturation;
	corners[0].cornerRadius = look.radius;
	corners[0].customShader = !look.hasShader || shader.path.empty() ? nullptr : &shader;

	if (!look.isCut)
	{
		Renderer::drawTriangleStrips(corners, 4);
		return;
	}

	const float* area = look.cut.area;
	std::vector<float> cutPlace = { area[0], area[1], area[2], area[3], look.cut.radius };
	if (mCutPlace != cutPlace)
	{
		mCut = Renderer::createRoundRect(area[0], area[1], area[2], area[3], look.cut.radius);
		mCutPlace = std::move(cutPlace);
	}
	Renderer::setStencil(mCut.data(), static_cast<unsigned int>(mCut.size()));
	Renderer::drawTriangleStrips(corners, 4);
	Renderer::disableStencil();
}
