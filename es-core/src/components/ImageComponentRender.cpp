// Rendering for ImageComponent.
//
// render() draws the cached vertices with the current opacity, color shift,
// reflection and round-corner shader. updateColors() and updateRoundCorners()
// translate the component state into renderer colors and shader parameters;
// they are called whenever the texture vertices are rebuilt.
//
#include "components/ImageComponent.h"

#include "resources/TextureResource.h"
#include "es_rust.h"
#include "Log.h"
#include "Settings.h"
#include "ThemeData.h"
#include "LocaleES.h"
#include "utils/FileSystemUtil.h"
#include "playlists/AnimatedGifPlaylist.h"
#include "playlists/M3uPlaylist.h"
#include "utils/StringUtil.h"

void ImageComponent::updateColors()
{
	const float opacity = es_image_opacity(getOpacity(), mFading ? mFadeOpacity : 255);

	const unsigned int color = Renderer::convertColor(es_color_fade(mColorShift, opacity));
	const unsigned int colorEnd = Renderer::convertColor(es_color_fade(mColorShiftEnd, opacity));

	mVertices[0].col = color;
	mVertices[1].col = mColorGradientHorizontal ? colorEnd : color;
	mVertices[2].col = mColorGradientHorizontal ? color : colorEnd;
	mVertices[3].col = colorEnd;
}

void ImageComponent::updateRoundCorners()
{
	if (mRoundCorners <= 0 || Renderer::shaderSupportsCornerSize(mCustomShader.path))
	{
		mRoundCornerStencil.clear();
		return;
	}

	const EsImage image = getImage();
	float place[4];
	es_image_rounded(&image, place);
	const float radius = es_image_radius(mRoundCorners, place[2], place[3]);
	mRoundCornerStencil = Renderer::createRoundRect(place[0], place[1], place[2], place[3], radius);
}

void ImageComponent::render(const Transform4x4f& parentTrans)
{
	if (!mVisible)
		return;

	watchTextureLoading();   // Required when hosted in a grid/list

	if (!mTextureLoaded && mTexture && !mTexture->isLoaded())
	{
		mTexture->bind();
		return;
	}

	Transform4x4f trans = parentTrans * getTransform();

	// Don't use soft clip if rotation applied : let renderer do the work
	if (mCheckClipping && mRotation == 0 && trans.r0().y() == 0)
	{
		auto rect = Renderer::getScreenRect(trans, mSize);
		if (!Renderer::isVisibleOnScreen(rect))
			return;
	}

	if (mColorShift == 0)
	{
		GuiComponent::renderChildren(trans);
		return;
	}

	if (Settings::DebugMouse() && mIsMouseOver)
	{
		Renderer::setMatrix(trans);
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0xFF000033, 0xFF000033);
	}
	else if (Settings::DebugImage() || (Settings::DebugMouse() && mIsMouseOver))
	{
		Renderer::setMatrix(trans);
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0x00000033, 0x00000033);
	}

	if (mTexture && getOpacity() > 0)
	{
		if (Settings::DebugImage())
		{
			const Vector2f targetSizePos = (mTargetSize - mSize) * mOrigin * -1;
			Renderer::drawRect(targetSizePos.x(), targetSizePos.y(), mTargetSize.x(), mTargetSize.y(), 0xFF000033, 0xFF000033);
		}

		// actually draw the image
		// The bind() function returns false if the texture is not currently loaded. A blank
		// texture is bound in this case but we want to handle a fade so it doesn't just 'jump' in
		// when it finally loads
		if (!mTexture->bind())
		{
			fadeIn(false);
			return;
		}

		beginCustomClipRect();

		const int8_t horizontal = mHorizontalAlignment == ALIGN_LEFT ? -1 : (mHorizontalAlignment == ALIGN_RIGHT ? 1 : 0);
		const int8_t vertical = mVerticalAlignment == ALIGN_TOP ? -1 : (mVerticalAlignment == ALIGN_BOTTOM ? 1 : 0);
		const EsImage image = getImage();
		float moves[2][2];
		es_image_alignment(&image, horizontal, vertical, moves);
		for (const auto& move : moves)
			trans.translate(move[0], move[1]);

		Renderer::setMatrix(trans);

		fadeIn(true);

		mVertices->saturation = mSaturation;
		mVertices->customShader = !mCustomShaderEnabled || mCustomShader.path.empty() ? nullptr : &mCustomShader;

		if (mRoundCorners > 0 && mRoundCornerStencil.size() > 0)
		{
			Renderer::setStencil(mRoundCornerStencil.data(), mRoundCornerStencil.size());
			Renderer::drawTriangleStrips(&mVertices[0], 4);
			Renderer::disableStencil();
		}
		else
		{
			mVertices->cornerRadius = es_image_radius(mRoundCorners, mSize.x(), mSize.y());
			Renderer::drawTriangleStrips(&mVertices[0], 4);
		}

		if (mReflection.x() != 0 || mReflection.y() != 0)
		{
			uint32_t colors[2];
			es_image_reflection(mColorShift, es_image_opacity(getOpacity(), mFading ? mFadeOpacity : 255), &mReflection.x(), colors);
			const unsigned int colorT = Renderer::convertColor(colors[0]);
			const unsigned int colorB = Renderer::convertColor(colors[1]);

			int h = mVertices[1].pos.y() - mVertices[0].pos.y();

			if (mReflectOnBorders)
				h = mTargetSize.y();

			Renderer::Vertex mirrorVertices[4];

			mirrorVertices[0] = {
				{ mVertices[0].pos.x(), mVertices[0].pos.y() + h },
				{ mVertices[0].tex.x(), mVertices[1].tex.y() },
				colorT
			};

			mirrorVertices[1] = {
				{ mVertices[1].pos.x(), mVertices[1].pos.y() + h },
				{ mVertices[1].tex.x(), mVertices[0].tex.y() },
				colorB
			};

			mirrorVertices[2] = {
				{ mVertices[2].pos.x(), mVertices[2].pos.y() + h },
				{ mVertices[2].tex.x(), mVertices[3].tex.y() },
				colorT
			};

			mirrorVertices[3] = {
				{ mVertices[3].pos.x(), mVertices[3].pos.y() + h },
				{ mVertices[3].tex.x(), mVertices[2].tex.y() },
				colorB
			};

			Renderer::drawTriangleStrips(&mirrorVertices[0], 4);
		}

		GuiComponent::renderChildren(trans);

		endCustomClipRect();
	}
	else
		GuiComponent::renderChildren(trans);
}
