// Theme and property handling for ImageComponent.
//
// applyTheme() reads the standard image element attributes (path, tile,
// max/min size, crop, flip, color shift, reflection and corners) from the
// active theme. getProperty()/setProperty() expose the same values through
// the generic component property interface used by themes and animations.
//
#include "components/ImageComponent.h"

#include "resources/TextureResource.h"
#include "Log.h"
#include "Settings.h"
#include "ThemeData.h"
#include "LocaleES.h"
#include "utils/FileSystemUtil.h"
#include "playlists/AnimatedGifPlaylist.h"
#include "playlists/M3uPlaylist.h"
#include "utils/StringUtil.h"

ThemeData::ThemeElement::Property ImageComponent::getProperty(const std::string name)
{
	Vector2f scale = getParent() ? getParent()->getSize() : Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());

	if (name == "size" || name == "maxSize" || name == "minSize")
		return mSize / scale;
	else if (name == "color")
		return mColorShift;
	else if (name == "colorEnd")
		return mColorShiftEnd;
	else if (name == "reflexion")
		return mReflection;
	else if (name == "roundCorners")
		return mRoundCorners;
	else if (name == "path")
		return mPath;
	else if (name == "default")
		return mDefaultPath;
	else if (name == "saturation")
		return mSaturation;
	else if (name == "autoFade")
		return mAllowFading;
	else if (name == "shader.enabled")
		return mCustomShaderEnabled;
	else if (Utils::String::startsWith(name, "shader."))
	{
		auto prop = name.substr(7);

		auto it = mCustomShader.parameters.find(prop);
		if (it != mCustomShader.parameters.cend())
			return Utils::String::toFloat(it->second);

		return 0.0f;
	}

	return GuiComponent::getProperty(name);
}

void ImageComponent::setProperty(const std::string name, const ThemeData::ThemeElement::Property& value)
{
	Vector2f scale = getParent() ? getParent()->getSize() : Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());

	if (value.type == ThemeData::ThemeElement::Property::PropertyType::Float && name == "w")
	{
		mSourceBounds.z() = value.f;
		mTargetSize = Vector2f(value.f * scale.x(), mTargetSize.y());
		resize();
	}
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Float && name == "h")
	{
		mSourceBounds.w() = value.f;
		mTargetSize = Vector2f(mTargetSize.x(), value.f * scale.y());
		resize();
	}
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Pair && (name == "maxSize" || name == "minSize"))
	{
		mSourceBounds.zw() = value.v;
		mTargetSize = Vector2f(value.v.x() * scale.x(), value.v.y() * scale.y());
		resize();
	}
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Int && name == "color")
	{
		if (mColorShift == mColorShiftEnd)
			setColorShift(value.i);
		else
		{
			mColorShift = value.i;
			updateColors();
		}
	}
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Bool && name == "autoFade")
		setAllowFading(value.b);
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Int && name == "colorEnd")
		setColorShiftEnd(value.i);
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Pair && name == "reflexion")
		mReflection = value.v;
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Float && name == "roundCorners")
		setRoundCorners(value.f);
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::String && name == "default")
	{
		if (mDefaultPath != value.s && !value.s.empty() && Utils::FileSystem::exists(value.s) && mPath.empty())
		{
			setDefaultImage(value.s);
			setImage("");
		}
		else
			mDefaultPath = value.s;
	}
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::String && name == "path")
		setImage(value.s);   // , false, getMaxSizeInfo()
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Float && name == "saturation")
		setSaturation(value.f);
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Bool && name == "shader.enabled")
		mCustomShaderEnabled = (bool)(int)value.b;
	else if (value.type == ThemeData::ThemeElement::Property::PropertyType::Float && Utils::String::startsWith(name, "shader."))
	{
		auto prop = name.substr(7);

		if (prop == "enabled")
			mCustomShaderEnabled = (bool)(int)value.f;
		else
		{
			auto it = mCustomShader.parameters.find(prop);
			if (it != mCustomShader.parameters.cend())
				it->second = std::to_string(value.f);
			// mCustomShader.parameters[prop] = std::to_string(value.f);
		}
	}
	else
		GuiComponent::setProperty(name, value);
}
