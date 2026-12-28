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

	if (mTexture != nullptr)
		mTexture->setRequired(false);
}

void NinePatchComponent::render(const Transform4x4f& parentTrans)
{
	if (!mVisible || mTexture == nullptr)
		return;

	if (!mTextureLoaded && mTexture->isLoaded())
	{
		mTextureLoaded = true;
		mTexture->setRequired(isShowing());
		updateTexture();
	}

	RustComponent::render(parentTrans);
}

bool NinePatchComponent::bindTexture(int /*number*/)
{
	return mTexture != nullptr && mTexture->bind();
}

void NinePatchComponent::setImagePath(const std::string& path, bool asyncLoading)
{
	if (mPath == path)
		return;

	mPath = path;
	es_frame_set_picture(state(), mPath == ":/frame.png");

	if (mTexture != nullptr)
		mTexture->setRequired(false);

	const auto previous = mTexture;   // it is not unloaded before the new one is there
	mTexture = TextureResource::get(mPath, false, true, !asyncLoading);
	mTextureLoaded = mTexture != nullptr && mTexture->isLoaded();

	if (isShowing() && mTexture != nullptr)
		mTexture->setRequired(true);

	updateTexture();
}

// Until the new picture is loaded, the size of the old one is kept
void NinePatchComponent::updateTexture()
{
	if (mTexture == nullptr || !mTexture->isLoaded())
		return;

	forgetBehind();
	const Vector2i pixels = mTexture->getSize();
	const float size[2] = { static_cast<float>(pixels.x()), static_cast<float>(pixels.y()) };
	const bool isEmpty = pixels.x() <= 0 || pixels.y() <= 0;
	if (isEmpty)
		LOG(LogWarning) << "NinePatchComponent missing texture!";

	es_frame_set_texture(state(), isEmpty ? nullptr : size);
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

	if (mTexture != nullptr)
		mTexture->setRequired(true);
}

void NinePatchComponent::onHide()
{
	GuiComponent::onHide();

	// It is not a resource that is loaded again after a restart of the renderer
	forgetBehind();

	if (mTexture != nullptr)
		mTexture->setRequired(false);
}
