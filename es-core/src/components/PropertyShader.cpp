#include "components/PropertyHelpers.h"

#include "es_rust_core_grid_image.h"
#include "utils/RustText.h"

float shaderPropertyValue(const Renderer::ShaderInfo& shader, const std::string& name)
{
	std::string parameter;
	es_core_shader_parameter_name(Utils::RustText::view(name), &parameter, Utils::RustText::append);
	const auto it = shader.parameters.find(parameter);
	const bool hasValue = it != shader.parameters.cend();
	return es_core_shader_parameter_float(hasValue, hasValue ? Utils::RustText::view(it->second) : Utils::RustText::view(""));
}

void setShaderPropertyValue(Renderer::ShaderInfo& shader, const std::string& name, double value)
{
	std::string parameter;
	es_core_shader_parameter_name(Utils::RustText::view(name), &parameter, Utils::RustText::append);
	const auto it = shader.parameters.find(parameter);
	if (it == shader.parameters.cend())
		return;

	std::string text;
	es_core_shader_parameter_text(value, &text, Utils::RustText::append);
	it->second = text;
}
