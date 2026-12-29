#include "components/PostProcessShaderComponent.h"

#include "Settings.h"
#include "Window.h"
#include "es_rust_post_process_shader.h"
#include "renderers/Renderer.h"
#include "utils/RustText.h"

#include <map>
#include <string>
#include <vector>

using Property = ThemeData::ThemeElement::Property;

namespace
{
	EsPostProcessShaderProperty toRust(const std::string& name, const Property& value)
	{
		return { Utils::RustText::view(name), value.type == Property::PropertyType::String, Utils::RustText::view(value.s) };
	}

	void addParameter(void* out, EsText name, EsText value)
	{
		(*static_cast<std::map<std::string, std::string>*>(out))[Utils::RustText::text(name)] = Utils::RustText::text(value);
	}
}   // namespace

// Applies a screen shader to everything rendered below this component. When a
// clip rect is active and no launch transition is running, the shader output is
// captured into a texture so the clipped children can be composited in place.
PostProcessShaderComponent::PostProcessShaderComponent(Window* window)
    : GuiComponent(window), mState(es_post_process_shader_new())
{
}

PostProcessShaderComponent::~PostProcessShaderComponent()
{
	es_post_process_shader_free(mState);
}

void PostProcessShaderComponent::render(const Transform4x4f& parentTrans)
{
	if (!es_post_process_shader_should_render(mState, mVisible))
		return;

	Transform4x4f trans = parentTrans * getTransform();

	auto rect = Renderer::getScreenRect(trans, mSize);
	const bool isOnScreen = Renderer::isVisibleOnScreen(rect);
	const Vector4f clip = getClipRect();
	const float clipRect[4] = { clip.x(), clip.y(), clip.z(), clip.w() };
	const EsPostProcessShaderPlan plan = es_post_process_shader_plan(mState, isOnScreen, clipRect, GuiComponent::isLaunchTransitionRunning, Settings::DebugImage());
	if (plan.action == ES_POST_PROCESS_SHADER_SKIP)
		return;

	if (plan.drawDebug)
	{
		Renderer::setMatrix(trans);
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0xFF00FF50, 0xFF00FF50);
	}

	std::string shaderPath;
	es_post_process_shader_path(mState, &shaderPath, Utils::RustText::append);
	std::map<std::string, std::string> parameters;
	es_post_process_shader_parameters(mState, &parameters, addParameter);

	if (plan.action == ES_POST_PROCESS_SHADER_CAPTURE)
	{
		unsigned int textureId = (unsigned int)-1;
		Renderer::postProcessShader(shaderPath, rect.x, rect.y, rect.w, rect.h, parameters, &textureId);
		if (es_post_process_shader_has_texture(textureId))
		{
			Renderer::Vertex vertices[4];
			vertices[0] = { { (float)rect.x, (float)rect.y }, { 0.0f, 1.0f }, 0xFFFFFFFF };
			vertices[1] = { { (float)rect.x, (float)rect.y + rect.h }, { 0.0f, 0.0f }, 0xFFFFFFFF };
			vertices[2] = { { (float)rect.x + rect.w, (float)rect.y }, { 1.0f, 1.0f }, 0xFFFFFFFF };
			vertices[3] = { { (float)rect.x + rect.w, (float)rect.y + rect.h }, { 1.0f, 0.0f }, 0xFFFFFFFF };

			Renderer::setMatrix(Transform4x4f::Identity());
			Renderer::bindTexture(textureId);

			beginCustomClipRect();
			Renderer::drawTriangleStrips(&vertices[0], 4, Renderer::Blend::ONE, Renderer::Blend::ONE);
			GuiComponent::renderChildren(trans);
			endCustomClipRect();

			Renderer::destroyTexture(textureId);
		}
		else
		{
			beginCustomClipRect();
			GuiComponent::renderChildren(trans);
			endCustomClipRect();
		}
	}
	else
		Renderer::postProcessShader(shaderPath, rect.x, rect.y, rect.w, rect.h, parameters);
}

void PostProcessShaderComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	GuiComponent::applyTheme(theme, view, element, properties);

	const ThemeData::ThemeElement* elem = theme->getElement(view, element, getThemeTypeName());
	if (elem == nullptr)
		return;

	std::vector<EsPostProcessShaderProperty> list;
	list.reserve(elem->properties.size());
	for (const auto& prop : elem->properties)
		list.push_back(toRust(prop.first, prop.second));

	es_post_process_shader_apply_theme(mState, list.data(), list.size());
}

ThemeData::ThemeElement::Property PostProcessShaderComponent::getProperty(const std::string name)
{
	std::string value;
	if (es_post_process_shader_get_property(mState, Utils::RustText::view(name), &value, Utils::RustText::append))
		return Property(value);
	return GuiComponent::getProperty(name);
}

void PostProcessShaderComponent::setProperty(const std::string name, const ThemeData::ThemeElement::Property& value)
{
	if (!es_post_process_shader_set_property(mState, Utils::RustText::view(name), value.type == Property::PropertyType::String, Utils::RustText::view(value.s)))
		GuiComponent::setProperty(name, value);
}
