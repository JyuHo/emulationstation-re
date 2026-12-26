// What the shader of the menus of a theme does behind a frame, such as a blur. The result is kept in a texture while
// the frame does not change.
#include "components/NinePatchComponent.h"

#include "es_rust_widget.h"
#include "math/Misc.h"
#include "renderers/Renderer.h"

void NinePatchComponent::setPostProcessShader(const Renderer::ShaderInfo& shader, bool cacheable)
{
	mBehindShader = shader;
	mIsBehindKept = cacheable;
}

void NinePatchComponent::forgetBehind()
{
	if (mBehindTextureId == NO_TEXTURE)
		return;

	Renderer::destroyTexture(mBehindTextureId);
	mBehindTextureId = NO_TEXTURE;
}

void NinePatchComponent::changeBehind(const Transform4x4f& place)
{
	if (mBehindShader.path.empty())
		return;

	const auto rect = Renderer::getScreenRect(place, mSize);
	const Vector2f corner = getCornerSize();
	const float left = rect.x + corner.x() / 2.0f;
	const float top = rect.y + corner.y() / 2.0f;
	const float width = rect.w - corner.x();
	const float height = rect.h - corner.y();

	if (Renderer::getScreenRotate() != 0)
	{
		Renderer::postProcessShader(mBehindShader.path, left, top, width, height, mBehindShader.parameters);
		return;
	}

	const int margin = 50;   // in pixels, for the shaders that look around
	const int x = Math::max(0.0f, left - margin);
	const int y = Math::max(0.0f, top - margin);
	const int w = Math::min((float)Renderer::getScreenWidth(), width + 2 * margin);
	const int h = Math::min((float)Renderer::getScreenHeight(), height + 2 * margin);

	if (mBehindTextureId == NO_TEXTURE)
		Renderer::postProcessShader(mBehindShader.path, x, y, w, h, mBehindShader.parameters, &mBehindTextureId);

	if (mBehindTextureId == NO_TEXTURE)
		return;

	const unsigned int color = Renderer::convertColor(0xFFFFFF00 | getOpacity());
	const Renderer::Vertex vertices[4] = {
		{ { (float)x, (float)y }, { 0.0f, 1.0f }, color },
		{ { (float)x, (float)y + h }, { 0.0f, 0.0f }, color },
		{ { (float)x + w, (float)y }, { 1.0f, 1.0f }, color },
		{ { (float)x + w, (float)y + h }, { 1.0f, 0.0f }, color }
	};

	Renderer::setMatrix(Transform4x4f::Identity());
	Renderer::bindTexture(mBehindTextureId);
	Renderer::pushClipRect((int)left, (int)top, (int)width, (int)height);
	Renderer::drawTriangleStrips(vertices, 4);
	Renderer::popClipRect();

	if (!mIsBehindKept || es_frame_is_animated(state()))
		forgetBehind();
}
