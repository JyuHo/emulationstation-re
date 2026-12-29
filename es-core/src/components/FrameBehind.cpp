#include "components/FrameBehind.h"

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
	const float left = rect.x + corner.x() / 2.0f;
	const float top = rect.y + corner.y() / 2.0f;
	const float width = rect.w - corner.x();
	const float height = rect.h - corner.y();

	if (Renderer::getScreenRotate() != 0)
	{
		Renderer::postProcessShader(mShader.path, left, top, width, height, mShader.parameters);
		return;
	}

	const int margin = 50;   // in pixels, for the shaders that look around
	const int x = Math::max(0.0f, left - margin);
	const int y = Math::max(0.0f, top - margin);
	const int w = Math::min((float)Renderer::getScreenWidth(), width + 2 * margin);
	const int h = Math::min((float)Renderer::getScreenHeight(), height + 2 * margin);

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
	Renderer::pushClipRect((int)left, (int)top, (int)width, (int)height);
	Renderer::drawTriangleStrips(vertices, 4);
	Renderer::popClipRect();

	if (!mIsKept || isAnimated)
		forget();
}
