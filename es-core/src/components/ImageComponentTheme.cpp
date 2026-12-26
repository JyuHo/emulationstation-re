// Theme and property handling for ImageComponent.
//
// applyTheme() reads the standard image element attributes (path, tile,
// max/min size, crop, flip, color shift, reflection and corners) from the
// active theme. getProperty()/setProperty() expose the same values through
// the generic component property interface used by themes and animations.
//
#include "components/ImageComponent.h"

#include "es_rust_picture.h"
#include "utils/StringUtil.h"
#include "ThemeData.h"

void ImageComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	using namespace ThemeFlags;

	const ThemeData::ThemeElement* elem = theme->getElement(view, element, getThemeTypeName());
	if (!elem)
		return;

	if (properties & ThemeFlags::SIZE)
	{
		Vector4f clientRectangle = getParent() ? getParent()->getClientRect() : Vector4f(0, 0, (float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
		Vector2f scale = Vector2f(clientRectangle.z(), clientRectangle.w());

		if (elem->has("size"))
		{
			mSourceBounds.zw() = elem->get<Vector2f>("size");
			setResize(elem->get<Vector2f>("size") * scale);
		}
		else if (elem->has("maxSize"))
		{
			mSourceBounds.zw() = elem->get<Vector2f>("maxSize");
			setMaxSize(elem->get<Vector2f>("maxSize") * scale);
		}
		else if (elem->has("minSize"))
		{
			mSourceBounds.zw() = elem->get<Vector2f>("minSize");
			setMinSize(elem->get<Vector2f>("minSize") * scale);
		}

		if (elem->has("w"))
		{
			mSourceBounds.z() = elem->get<float>("w");
			setTarget(elem->get<float>("w") * scale.x(), getTargetSize().y());
			resize();
		}

		if (elem->has("h"))
		{
			mSourceBounds.w() = elem->get<float>("h");
			setTarget(getTargetSize().x(), elem->get<float>("h") * scale.y());
			resize();
		}
	}

	if (properties & COLOR)
	{
		setMirroring(Vector2f::Zero());
		mPicture->reflectsOnFrame = false;
		setFromTheme(*elem, { "color", "colorEnd", "gradientType", "reflexion", "reflexionOnFrame" });
		updateColors();

		if (elem->has("linearSmooth"))
			mLinear = elem->get<bool>("linearSmooth");

		if (elem->has("saturation"))
			setSaturation(Math::clamp(elem->get<float>("saturation"), 0.0f, 1.0f));

		if (ThemeData::parseCustomShader(elem, &mCustomShader))
			updateRoundCorners();
	}

	if (elem->has("shared"))
		mSharedTexture = elem->get<bool>("shared");

	if (properties & ThemeFlags::ROTATION && elem->has("flipX"))
		setFlipX(elem->get<bool>("flipX"));

	if (properties & ThemeFlags::ROTATION && elem->has("flipY"))
		setFlipY(elem->get<bool>("flipY"));

	setFromTheme(*elem, { "autoFade" });

	if (properties & ALIGNMENT)
		setFromTheme(*elem, { "horizontalAlignment", "verticalAlignment" });

	if (properties & ALIGNMENT && elem->has("roundCorners"))
		setRoundCorners(elem->get<float>("roundCorners"));

	GuiComponent::applyTheme(theme, view, element, properties & ~ThemeFlags::SIZE);

	if (elem->has("default"))
		setDefaultImage(elem->get<std::string>("default"));

	if (properties & PATH)
	{
		if (elem->has("path"))
		{
			auto path = elem->get<std::string>("path");

			if (!path.empty() && path[0] != '{')
			{
				mPath = "";

				if (mPlaylist == nullptr)
				{
					bool tile = (elem->has("tile") && elem->get<bool>("tile"));
					setImage(path, tile);
				}
			}
		}
		else if (!mDefaultPath.empty() && mPlaylist == nullptr)
			setImage("");
	}

	for (const auto& child : elem->children)
	{
		if (child.second.type != "shader")
			continue;

		if (child.second.has("enabled"))
			mPicture->hasShader = child.second.get<bool>("enabled");

		for (const auto& prop : child.second.properties)
		{
			if (prop.second.type == ThemeData::ThemeElement::Property::PropertyType::String && Utils::String::endsWith(prop.first, "_binding"))
				mBindingExpressions["shader." + Utils::String::replace(prop.first, "_binding", "")] = prop.second.s;
		}
	}
}
