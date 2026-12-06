#include "components/TextComponent.h"

#include "utils/StringUtil.h"
#include "Log.h"
#include "Settings.h"
#include "LocaleES.h"

#define AUTO_SCROLL_RESET_DELAY 6000
#define AUTO_SCROLL_DELAY 6000   // ms to wait before we start to scroll
#define AUTO_SCROLL_SPEED 150    // ms between scrolls

void TextComponent::render(const Transform4x4f& parentTrans)
{
	if (!mVisible || (mColor & 0xFFu) == 0)
		return;

	Transform4x4f trans = parentTrans * getTransform();

	auto rect = Renderer::getScreenRect(trans, mSize);
	if (mRotation == 0 && trans.r0().y() == 0 && !Renderer::isVisibleOnScreen(rect))
		return;

	if (mRenderBackground && mBgColor != 0)
	{
		Renderer::setMatrix(trans);

		auto bgColor = (mBgColor & 0xFFFFFF00u) | (unsigned char)((mBgColor & 0xFFu) * (getOpacity() / 255.0));
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), bgColor, bgColor);
	}

	if (mTextCache == nullptr && mFont != nullptr && !mText.empty())
	{
		buildTextCache();
		onColorChanged();
	}

	if (mTextCache == nullptr || mFont == nullptr)
	{
		GuiComponent::renderChildren(trans);
		return;
	}

	mTextCache->setCustomShader(nullptr);

	bool popClipRect = false;

	if (mRotation == 0 && trans.r0().y() == 0)
	{
		if (mExtraType == ExtraType::EXTRACHILDREN && mVerticalAlignment == Alignment::ALIGN_TOP && mMultiline == MultiLineType::MULTILINE && mAutoScroll == AutoScrollType::NONE)
		{
			// Clip multiline - non partial lines
			auto lineHeight = mFont->getHeight(mLineSpacing);
			if (lineHeight > 0)
			{
				auto lines = (int)(rect.h / lineHeight);
				rect.h = lineHeight * lines + 1;
			}

			Renderer::pushClipRect(rect);
			popClipRect = true;
		}
		else if (mAutoScroll != AutoScrollType::NONE || mExtraType == ExtraType::EXTRACHILDREN)
		{
			if (mAutoScroll == AutoScrollType::VERTICAL)
			{
				Renderer::ShaderInfo shader;
				shader.path = ":/shaders/vscrolleffect.glsl";
				shader.parameters["s_offset"] = std::to_string((float)mMarqueeOffset);
				shader.parameters["s_height"] = std::to_string(rect.h);
				shader.parameters["s_forcetop"] = "4";
				shader.parameters["s_forcebottom"] = "4";
				mTextCache->setCustomShader(&shader);

				// Clip multiline - non partial lines
				/*
				auto lineHeight = mFont->getHeight(mLineSpacing);
				if (lineHeight > 0)
				{
				    auto nonPartialLines = (int)(rect.h / lineHeight);
				    int decal = rect.h - (lineHeight * nonPartialLines);
				    shader.parameters["s_forcebottom"] = std::to_string(Math::max(4, decal));
				}*/
			}

			Renderer::pushClipRect(rect);
			popClipRect = true;
		}
	}

	beginCustomClipRect();

	const Vector2f& textSize = mTextCache->metrics.size;

	float yOff = 0;
	switch (mVerticalAlignment)
	{
	case ALIGN_BOTTOM:
		yOff = (getSize().y() - textSize.y() - mPadding.w());
		break;
	case ALIGN_CENTER:
		yOff = (getSize().y() - textSize.y()) / 2.0f;
		break;
	default:
		break;
	}

	Vector3f off(mPadding.x(), mPadding.y() + yOff, 0);

	if (Settings::DebugText() || (Settings::DebugMouse() && mIsMouseOver))
	{
		// draw the "textbox" area, what we are aligned within
		Renderer::setMatrix(trans);
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0xFF000033, 0xFF000033);
	}

	Transform4x4f drawTrans = trans;

	if (mMarqueeOffset != 0.0)
	{
		if (mAutoScroll == AutoScrollType::VERTICAL)
			trans.translate(off - Vector3f(0, (float)mMarqueeOffset, 0));
		else
			trans.translate(off - Vector3f((float)mMarqueeOffset, 0, 0));
	}
	else
		trans.translate(off);

	// draw the text area, where the text actually is going
	if (Settings::DebugText())
	{
		Renderer::setMatrix(trans);

		switch (mHorizontalAlignment)
		{
		case ALIGN_LEFT:
			Renderer::drawRect(0.0f, 0.0f, mTextCache->metrics.size.x(), mTextCache->metrics.size.y(), 0x00000033, 0x00000033);
			break;
		case ALIGN_CENTER:
			Renderer::drawRect((mSize.x() - mTextCache->metrics.size.x()) / 2.0f, 0.0f, mTextCache->metrics.size.x(), mTextCache->metrics.size.y(), 0x00000033, 0x00000033);
			break;
		case ALIGN_RIGHT:
			Renderer::drawRect(mSize.x() - mTextCache->metrics.size.x(), 0.0f, mTextCache->metrics.size.x(), mTextCache->metrics.size.y(), 0x00000033, 0x00000033);
			break;
		default:
			break;
		}
	}

	mFont->renderTextCacheEx(mTextCache.get(), trans, mGlowSize, mGlowColor, mGlowOffset, getOpacity());

	// render currently selected item text again if
	// marquee is scrolled far enough for it to repeat

	if (mMarqueeOffset2 != 0.0 && mAutoScroll != AutoScrollType::VERTICAL)
	{
		trans = drawTrans;
		trans.translate(off - Vector3f((float)mMarqueeOffset2, 0, 0));
		mFont->renderTextCacheEx(mTextCache.get(), trans, mGlowSize, mGlowColor, mGlowOffset, getOpacity());
	}

	if (mReflection.x() != 0 || mReflection.y() != 0)
	{
		Transform4x4f mirror = trans;
		mirror.translate(-off);
		mirror.r1().y() = -mirror.r1().y();
		mirror.r3().y() = mirror.r3().y() + off.y() + textSize.y();

		if (mReflectOnBorders)
			mirror.r3().y() = mirror.r3().y() + mSize.y();
		else
			mirror.r3().y() = mirror.r3().y() + textSize.y();

		Renderer::setMatrix(mirror);

		float baseOpacity = getOpacity() / 255.0;
		float alpha = baseOpacity * ((mColor & 0x000000ffu)) / 255.0;
		float alpha2 = baseOpacity * alpha * mReflection.y();

		alpha *= mReflection.x();

		const unsigned int colorT = Renderer::convertColor((mColor & 0xffffff00) + (unsigned char)(255.0 * alpha));
		const unsigned int colorB = Renderer::convertColor((mColor & 0xffffff00) + (unsigned char)(255.0 * alpha2));

		mFont->renderGradientTextCache(mTextCache.get(), colorB, colorT);
	}

	GuiComponent::renderChildren(drawTrans);

	endCustomClipRect();

	if (popClipRect)
		Renderer::popClipRect();
}
