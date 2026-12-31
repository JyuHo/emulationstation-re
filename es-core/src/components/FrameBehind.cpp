#include "components/FrameBehind.h"

#include "es_rust_core_components_b.h"
#include "math/Misc.h"
#include "renderers/Renderer.h"

void FrameBehind::set(const Renderer::ShaderInfo& shader, bool cacheable)
{
	mShader = shader;
	mIsKept = cacheable;
}

void FrameBehind::forget()
{
	if (mTexture == NO_TEXTURE)
		return;

	Renderer::destroyTexture(mTexture);
	mTexture = NO_TEXTURE;
}

void FrameBehind::change(const Transform4x4f& place, const Vector2f& size, const Vector2f& corner, unsigned char opacity, bool isAnimated)
{
	if (mShader.path.empty())
		return;

	const auto rect = Renderer::getScreenRect(place, size);
	const int32_t rectIn[4] = { rect.x, rect.y, rect.w, rect.h };
	const float cornerIn[2] = { corner.x(), corner.y() };
	const int32_t screen[2] = { Renderer::getScreenWidth(), Renderer::getScreenHeight() };
	const EsFrameBehindPlan plan = es_frame_behind_plan(rectIn, cornerIn, screen);

	if (Renderer::getScreenRotate() != 0)
	{
		Renderer::postProcessShader(mShader.path, plan.left, plan.top, plan.width, plan.height, mShader.parameters);
		return;
	}

	const int x = plan.x;
	const int y = plan.y;
	const int w = plan.w;
	const int h = plan.h;

	if (mTexture == NO_TEXTURE)
		Renderer::postProcessShader(mShader.path, x, y, w, h, mShader.parameters, &mTexture);

	if (mTexture == NO_TEXTURE)
		return;

	const unsigned int color = Renderer::convertColor(0xFFFFFF00 | opacity);
	const Renderer::Vertex vertices[4] = {
		{ { (float)x, (float)y }, { 0.0f, 1.0f }, color },
		{ { (float)x, (float)y + h }, { 0.0f, 0.0f }, color },
		{ { (float)x + w, (float)y }, { 1.0f, 1.0f }, color },
		{ { (float)x + w, (float)y + h }, { 1.0f, 0.0f }, color }
	};

	Renderer::setMatrix(Transform4x4f::Identity());
	Renderer::bindTexture(mTexture);
	Renderer::pushClipRect(plan.clipLeft, plan.clipTop, plan.clipWidth, plan.clipHeight);
	Renderer::drawTriangleStrips(vertices, 4);
	Renderer::popClipRect();

	if (es_frame_behind_forgets(mIsKept, isAnimated))
		forget();
}
