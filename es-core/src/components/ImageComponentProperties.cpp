// Theme and property handling for ImageComponent.
//
// applyTheme() reads the standard image element attributes (path, tile,
// max/min size, crop, flip, color shift, reflection and corners) from the
// active theme. getProperty()/setProperty() expose the same values through
// the generic component property interface used by themes and animations.
//
#include "components/ImageComponent.h"

#include "components/PropertyHelpers.h"
#include "es_rust_picture.h"
#include "es_rust_core_grid_image.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "ThemeData.h"

using Property = ThemeData::ThemeElement::Property;
using PropertyType = Property::PropertyType;

Property ImageComponent::getProperty(const std::string name)   // NOLINT(performance-unnecessary-value-param)
{
	const uint8_t kind = es_core_image_property_get(Utils::RustText::view(name));
	if (kind == ES_IMAGE_GET_SIZE)
		return relativePropertySize(mSize, getThemeScale());
	if (kind == ES_IMAGE_GET_PATH)
		return mPath;
	if (kind == ES_IMAGE_GET_DEFAULT)
		return mDefaultPath;
	if (kind != ES_IMAGE_GET_SHADER)
		return RustThemeComponent::getProperty(name);

	return shaderPropertyValue(mCustomShader, name);
}

// The themes write the sizes as parts of the parent
Vector2f ImageComponent::getThemeScale()
{
	return propertyScaleOf(this);
}

bool ImageComponent::setSizeProperty(const std::string& name, const Property& value)
{
	const Vector2f scale = getThemeScale();
	const Vector2f target = getTargetSize();
	const float scaleIn[2] = { scale.x(), scale.y() };
	const float targetIn[2] = { target.x(), target.y() };
	const float pair[2] = { value.v.x(), value.v.y() };
	const EsImageSizeProperty change = es_core_image_size_property(Utils::RustText::view(name), static_cast<uint8_t>(value.type), value.f, pair, scaleIn, targetIn);
	if (!change.applies)
		return false;

	if (change.first == 2)
	{
		mSourceBounds.z() = change.source[0];
		if (change.count > 1)
			mSourceBounds.w() = change.source[1];
	}
	else
		mSourceBounds.w() = change.source[0];

	setTarget(change.target[0], change.target[1]);
	resize();
	return true;
}

bool ImageComponent::setPathProperty(const std::string& name, const Property& value)
{
	const uint8_t action = es_core_image_path_property(Utils::RustText::view(name), value.type == PropertyType::String);
	if (action == ES_IMAGE_PATH_PROPERTY_NONE)
		return false;

	if (action == ES_IMAGE_PATH_PROPERTY_PATH)
	{
		setImage(value.s);
		return true;
	}

	const bool isShown = es_core_image_default_path_shown(Utils::RustText::view(mDefaultPath), Utils::RustText::view(value.s), mPath.empty(), nullptr,
	    [](void*, EsText candidate) -> bool
	    { return Utils::FileSystem::exists(Utils::RustText::text(candidate)); });
	setDefaultImage(value.s);
	if (isShown)
		setImage("");
	return true;
}

void ImageComponent::setProperty(const std::string name, const Property& value)   // NOLINT(performance-unnecessary-value-param)
{
	if (setSizeProperty(name, value) || setPathProperty(name, value))
		return;

	const EsImageSetPlan plan = es_core_image_property_set(Utils::RustText::view(name), static_cast<uint8_t>(value.type));
	if (plan.kind == ES_IMAGE_SET_BASE)
	{
		RustThemeComponent::setProperty(name, value);
		if (plan.updateColors)
			updateColors();
		return;
	}

	if (plan.kind == ES_IMAGE_SET_ROUND_CORNERS)
		setRoundCorners(value.f);
	else if (plan.kind == ES_IMAGE_SET_SHADER_ENABLED)
		mPicture->hasShader = es_core_shader_enabled(value.f);
	else
		setShaderPropertyValue(mCustomShader, name, value.f);
}
