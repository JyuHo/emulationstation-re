// What a shader of the menus of a theme does behind a nine patch, through FrameBehind.
#include "components/NinePatchComponent.h"

#include "es_rust_widget.h"

void NinePatchComponent::setPostProcessShader(const Renderer::ShaderInfo& shader, bool cacheable)
{
	mBehind.set(shader, cacheable);
}

void NinePatchComponent::forgetBehind()
{
	mBehind.forget();
}

void NinePatchComponent::changeBehind(const Transform4x4f& place, const Vector2f& size)
{
	mBehind.change(place, size, getCornerSize(), getOpacity(), es_frame_is_animated(state()));
}
