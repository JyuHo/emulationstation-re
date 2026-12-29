#include "components/NinePatchComponent.h"

#include "es_rust_widget.h"
#include "resources/TextureResource.h"
#include "Log.h"
#include "ThemeData.h"

NinePatchComponent::NinePatchComponent(Window* window, const std::string& path, unsigned int edgeColor, unsigned int centerColor)
    : RustThemeComponent(window)
{
	es_frame_init(state(), edgeColor, centerColor);
	setImagePath(path);
}

NinePatchComponent::~NinePatchComponent()
{
	forgetBehind();
}

void NinePatchComponent::render(const Transform4x4f& parentTrans)
{
	if (!mVisible)
		return;

	if (es_frame_arrive(state()))
		updateTexture();

	RustComponent::render(parentTrans);
}

std::shared_ptr<TextureResource> NinePatchComponent::getTexture() const
{
	return TextureResource::of(es_frame_texture(state()));
}

void NinePatchComponent::setImagePath(const std::string& path, bool asyncLoading)
{
	if (mPath == path)
		return;

	mPath = path;
	const auto texture = TextureResource::get(mPath, false, true, !asyncLoading);
	if (es_frame_set_picture(state(), TextureResource::handle(texture), mPath == ":/frame.png"))
		updateTexture();
}

void NinePatchComponent::updateTexture()
{
	forgetBehind();
	if (!es_frame_has_size(state()))
		LOG(LogWarning) << "NinePatchComponent missing texture!";
}

void NinePatchComponent::fitTo(const Vector2f& size, const Vector3f& position, const Vector2f& padding)
{
	const float inside[2] = { size.x(), size.y() };
	const float place[2] = { position.x(), position.y() };
	const float more[2] = { padding.x(), padding.y() };
	float area[4];
	es_frame_around(state(), inside, place, more, area);
	setSize(Vector2f(area[2], area[3]));
	setPosition(area[0], area[1]);
}

void NinePatchComponent::setEdgeColor(unsigned int edgeColor)
{
	uint32_t colors[2];
	es_frame_colors(state(), colors);
	if (colors[0] == edgeColor)
		return;

	es_frame_set_edge(state(), edgeColor);
	forgetBehind();
}

void NinePatchComponent::setCenterColor(unsigned int centerColor)
{
	uint32_t colors[2];
	es_frame_colors(state(), colors);
	if (colors[1] == centerColor)
		return;

	es_frame_set_center(state(), centerColor);
	forgetBehind();
}

Vector2f NinePatchComponent::getCornerSize() const
{
	Vector2f size;
	es_frame_corner(state(), &size.x());
	return size;
}

void NinePatchComponent::setCornerSize(const Vector2f& size)
{
	if (getCornerSize() == size)
		return;

	const float corner[2] = { size.x(), size.y() };
	es_frame_set_corner(state(), corner);
	forgetBehind();
}

void NinePatchComponent::setAnimateColor(unsigned int color)
{
	es_frame_animate(state(), color);
}

void NinePatchComponent::setAnimateTiming(float timing)
{
	es_frame_set_time(state(), timing);
}

void NinePatchComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	if (mPreviousSize == mSize)
		return;

	mPreviousSize = mSize;
	forgetBehind();
}

void NinePatchComponent::onOpacityChanged()
{
	forgetBehind();
}

void NinePatchComponent::onPaddingChanged()
{
	forgetBehind();
}

void NinePatchComponent::onShow()
{
	GuiComponent::onShow();

	es_frame_set_required(state(), true);
}

void NinePatchComponent::onHide()
{
	GuiComponent::onHide();

	// It is not a resource that is loaded again after a restart of the renderer
	forgetBehind();

	es_frame_set_required(state(), false);
}
