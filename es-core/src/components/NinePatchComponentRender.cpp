#include "components/NinePatchComponent.h"

#include "resources/TextureResource.h"
#include "renderers/Renderer.h"
#include "ThemeData.h"

// Draws the nine patches: corners keep their native size while the four edges
// and the center stretch with the component. The shader is applied to the whole
// frame after the patches so it also covers the corners.
void NinePatchComponent::render(const Transform4x4f& parentTrans)
{
	if (!mVisible || mTexture == nullptr)
		return;

	if (!mTextureLoaded && mTexture && mTexture->isLoaded())
	{
		mTextureLoaded = true;
		mTexture->setRequired(isShowing());

		buildVertices();
		updateColors();
	}

	if (mVertices == nullptr)
	{
		if (mTexture)
			mTexture->bind();

		return;
	}

	Transform4x4f trans = parentTrans * getTransform();

	auto rect = Renderer::getScreenRect(trans, mSize);
	if (mRotation == 0 && trans.r0().y() == 0 && !Renderer::isVisibleOnScreen(rect))
		return;

	if (!mCustomShader.path.empty() && mCustomShaderIsPostProcess)
	{
		int margin = 50;   // Apply pixel margin for postProcessShader

		int x = Math::max(0.0f, rect.x + mCornerSize.x() / 2.0f - margin);
		int y = Math::max(0.0f, rect.y + mCornerSize.y() / 2.0f - margin);
		int w = Math::min((float)Renderer::getScreenWidth(), rect.w - mCornerSize.x() + 2 * margin);
		int h = Math::min((float)Renderer::getScreenHeight(), rect.h - mCornerSize.y() + 2 * margin);

		if (Renderer::getScreenRotate() == 0)
		{
			if (mPostProcessTextureId == (unsigned int)-1)
				Renderer::postProcessShader(mCustomShader.path, x, y, w, h, mCustomShader.parameters, &mPostProcessTextureId);

			if (mPostProcessTextureId != (unsigned int)-1)
			{
				float xM = 0.0f;
				float yM = 0.0f;

				unsigned int color = Renderer::convertColor(0xFFFFFF00 | getOpacity());

				Renderer::Vertex vertices[4];
				vertices[0] = { { (float)x, (float)y }, { xM, 1.0f - yM }, color };
				vertices[1] = { { (float)x, (float)y + h }, { xM, yM }, color };
				vertices[2] = { { (float)x + w, (float)y }, { 1.0f - xM, 1.0f - yM }, color };
				vertices[3] = { { (float)x + w, (float)y + h }, { 1.0f - xM, yM }, color };

				Renderer::setMatrix(Transform4x4f::Identity());
				Renderer::bindTexture(mPostProcessTextureId);

				x = rect.x + mCornerSize.x() / 2.0f;
				y = rect.y + mCornerSize.y() / 2.0f;
				w = rect.w - mCornerSize.x();
				h = rect.h - mCornerSize.y();

				Renderer::pushClipRect(x, y, w, h);
				Renderer::drawTriangleStrips(&vertices[0], 4);
				Renderer::popClipRect();

				if (!mCustomShaderIsCacheable)
				{
					Renderer::destroyTexture(mPostProcessTextureId);
					mPostProcessTextureId = (unsigned int)-1;
				}
			}
		}
		else
		{
			Renderer::postProcessShader(mCustomShader.path,
			    rect.x + mCornerSize.x() / 2.0f,
			    rect.y + mCornerSize.y() / 2.0f,
			    rect.w - mCornerSize.x(),
			    rect.h - mCornerSize.y(),
			    mCustomShader.parameters);
		}
	}

	// Apply cornersize < 0 only with default ":/frame.png" image, not with customized ones
	if (mCornerSize.x() <= 1 && mCornerSize.y() <= 1 && mCornerSize.x() == mCornerSize.y() && mPath == ":/frame.png")
	{
		float opacity = getOpacity() / 255.0;

		unsigned int e = mEdgeColor;

		if (mAnimateTiming > 0)
		{
			float percent = std::abs(mAnimateTiming - mTimer) / mAnimateTiming;
			e = Renderer::mixColors(e, mAnimateColor, percent);
		}

		const unsigned int edgeColor = (e & 0xFFFFFF00) | (unsigned char)((e & 0xFF) * opacity);   // NOLINT

		Renderer::setMatrix(trans);

		if (mCornerSize.x() > 0)
		{
			int radius = Math::max(mSize.x(), mSize.y()) * mCornerSize.x();
			Renderer::drawRoundRect(0, 0, mSize.x(), mSize.y(), radius, edgeColor);
		}
		else
			Renderer::drawRect(0.0, 0.0, mSize.x(), mSize.y(), edgeColor, edgeColor);
	}
	else if (mTexture->bind())
	{
		if (mAnimateTiming > 0)
		{
			float opacity = getOpacity() / 255.0;

			unsigned int e = mEdgeColor;
			unsigned int c = mCenterColor;

			float percent = std::abs(mAnimateTiming - mTimer) / mAnimateTiming;
			e = Renderer::mixColors(e, mAnimateColor, percent);
			c = Renderer::mixColors(c, mAnimateColor, percent);

			const unsigned int edgeColor = Renderer::convertColor((e & 0xFFFFFF00) | (unsigned char)((e & 0xFF) * opacity));     // NOLINT
			const unsigned int centerColor = Renderer::convertColor((c & 0xFFFFFF00) | (unsigned char)((c & 0xFF) * opacity));   // NOLINT

			for (int i = 0; i < 6 * 9; i++)
				mVertices[i].col = edgeColor;

			for (int i = 0; i < 6; i++)
				mVertices[(4 * 6) + i].col = centerColor;
		}

		Renderer::setMatrix(trans);
		Renderer::drawTriangleStrips(&mVertices[0], 6 * 9);

		if (mAnimateTiming > 0)
			updateColors();
	}

	renderChildren(trans);
}
