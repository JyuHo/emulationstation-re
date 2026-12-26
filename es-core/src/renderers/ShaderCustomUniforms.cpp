#include "Shader.h"
#include "ShaderInternal.h"
#include "Log.h"
#include "utils/StringUtil.h"
#include "utils/RustText.h"
#include "es_rust_render.h"

namespace Renderer
{
	// Custom uniforms come from the theme shader parameters: a name and a value
	// that is parsed as a number, a boolean, a color or a string. Unknown names
	// are ignored, so a theme can ship parameters for a newer shader.
	void ShaderProgram::setCustomUniformsParameters(const std::map<std::string, std::string>& parameters)
	{
		// Reset values of custom uniforms that are not present in the parameters
		for (auto& item : mCustomUniforms)
		{
			if (parameters.find(item.first) != parameters.cend())
				continue;

			if (item.second.state == UniformInfo::State::ZERO)
				continue;

			item.second.state = UniformInfo::State::ZERO;
			item.second.value.clear();

			switch (item.second.type)
			{
			case GL_INT:
				SHADER_GL_CALL(glUniform1i(item.second.location, 0));
				break;
			case GL_FLOAT:
				SHADER_GL_CALL(glUniform1f(item.second.location, 0.0f));
				break;
			case GL_FLOAT_VEC2:
				SHADER_GL_CALL(glUniform2f(item.second.location, 0.0f, 0.0f));
				break;
			case GL_FLOAT_VEC4:
				SHADER_GL_CALL(glUniform4f(item.second.location, 0.0f, 0.0f, 0.0f, 0.0f));
				break;
			case GL_BOOL:
				SHADER_GL_CALL(glUniform1i(item.second.location, GL_FALSE));
				break;
			default:
				break;
			}
		}

		for (const auto& param : parameters)
			setUniformEx(param.first, param.second);
	}

	void ShaderProgram::setUniformEx(const std::string& name, const std::string& value)
	{
		auto it = mCustomUniforms.find(name);
		if (it == mCustomUniforms.cend())
			return;

		if (it->second.state == UniformInfo::State::VALUE && it->second.value == value)
			return;

		it->second.state = UniformInfo::State::VALUE;
		it->second.value = value;

		GLint location = it->second.location;

		switch (it->second.type)
		{
		case GL_INT:
			SHADER_GL_CALL(glUniform1i(location, Utils::String::toInteger(value)));
			break;
		case GL_FLOAT:
			SHADER_GL_CALL(glUniform1f(location, Utils::String::toFloat(value)));
			break;
		case GL_BOOL:
			SHADER_GL_CALL(glUniform1i(location, Utils::String::toBoolean(value) ? GL_TRUE : GL_FALSE));
			break;
		case GL_FLOAT_VEC2:
		{
			auto size = Vector2f::parseString(value);
			SHADER_GL_CALL(glUniform2f(location, size.x(), size.y()));
		}
		break;
		case GL_FLOAT_VEC4:
		{
			float numbers[4];
			es_shader_four_numbers(Utils::RustText::view(value), &numbers);
			SHADER_GL_CALL(glUniform4f(location, numbers[0], numbers[1], numbers[2], numbers[3]));
		}
		break;
		}
	}
}   // namespace Renderer
