// Theme and property handling for ImageComponent.
//
// applyTheme() reads the standard image element attributes (path, tile,
// max/min size, crop, flip, color shift, reflection and corners) from the
// active theme. getProperty()/setProperty() expose the same values through
// the generic component property interface used by themes and animations.
//
#include "components/ImageComponent.h"

#include "es_rust_picture.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "ThemeData.h"

using Property = ThemeData::ThemeElement::Property;
using PropertyType = Property::PropertyType;

static const std::string SHADER = "shader.";

Property ImageComponent::getProperty(const std::string name)   // NOLINT(performance-unnecessary-value-param)
{
	if (name == "size" || name == "maxSize" || name == "minSize")
		return mSize / getThemeScale();
	if (name == "path")
		return mPath;
	if (name == "default")
		return mDefaultPath;
	if (!Utils::String::startsWith(name, SHADER) || name == "shader.enabled")
		return RustThemeComponent::getProperty(name);

	const auto it = mCustomShader.parameters.find(name.substr(SHADER.size()));
	return it != mCustomShader.parameters.cend() ? Utils::String::toFloat(it->second) : 0.0f;
}

// The themes write the sizes as parts of the parent
Vector2f ImageComponent::getThemeScale()
{
	return getParent() ? getParent()->getSize() : Vector2f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
}

bool ImageComponent::setSizeProperty(const std::string& name, const Property& value)
{
	const Vector2f scale = getThemeScale();
	const Vector2f target = getTargetSize();

	if (value.type == PropertyType::Float && name == "w")
	{
		mSourceBounds.z() = value.f;
		setTarget(value.f * scale.x(), target.y());
	}
	else if (value.type == PropertyType::Float && name == "h")
	{
		mSourceBounds.w() = value.f;
		setTarget(target.x(), value.f * scale.y());
	}
	else if (value.type == PropertyType::Pair && (name == "maxSize" || name == "minSize"))
	{
		mSourceBounds.zw() = value.v;
		setTarget(value.v.x() * scale.x(), value.v.y() * scale.y());
	}
	else
		return false;

	resize();
	return true;
}

bool ImageComponent::setPathProperty(const std::string& name, const Property& value)
{
	if (value.type != PropertyType::String || (name != "default" && name != "path"))
		return false;

	if (name == "path")
	{
		setImage(value.s);
		return true;
	}

	const bool candidate = mDefaultPath != value.s && !value.s.empty();
	const bool exists = candidate && Utils::FileSystem::exists(value.s);
	const bool isShown = es_image_default_path_shown(Utils::RustText::view(mDefaultPath), Utils::RustText::view(value.s), mPath.empty(), exists);
	setDefaultImage(value.s);
	if (isShown)
		setImage("");
	return true;
}

void ImageComponent::setProperty(const std::string name, const Property& value)   // NOLINT(performance-unnecessary-value-param)
{
	if (setSizeProperty(name, value) || setPathProperty(name, value))
		return;

	if (value.type != PropertyType::Float || (name != "roundCorners" && !Utils::String::startsWith(name, SHADER)))
	{
		RustThemeComponent::setProperty(name, value);
		if (name == "color" || name == "colorEnd")
			updateColors();
		return;
	}

	if (name == "roundCorners")
		setRoundCorners(value.f);
	else if (name == "shader.enabled")
		mPicture->hasShader = (int)value.f != 0;
	else
	{
		const auto it = mCustomShader.parameters.find(name.substr(SHADER.size()));
		if (it != mCustomShader.parameters.cend())
			it->second = std::to_string(value.f);
	}
}
