#include "Renderer_GL3.h"

#include "RendererGL3Internal.h"

#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <map>
#include <string>
#include <vector>

namespace Renderer
{
	// Custom programs are shared by path and never owned by a draw call. The cache
	// survives resetCache() only long enough for its entries to be deleted there, so
	// every GL object a ShaderProgram owns is released while the context is current.
	namespace
	{
		std::map<std::string, ShaderProgram*> _customShaders;
		std::map<std::string, ShaderBatch*> _customShaderBatch;
	}   // namespace

	ShaderProgram* getShaderProgram(const std::string& shaderFile)
	{
		if (shaderFile.empty())
			return nullptr;

		auto it = _customShaders.find(shaderFile);
		if (it != _customShaders.cend())
			return it->second;

		ShaderProgram* customShader = new ShaderProgram();
		if (!customShader->loadFromFile(shaderFile))
		{
			delete customShader;
			customShader = nullptr;
		}

		_customShaders[shaderFile] = customShader;

		return customShader;
	}

	ShaderBatch* ShaderBatch::getShaderBatch(const char* shaderFile)
	{
		if (shaderFile == nullptr)
			return nullptr;

		auto it = _customShaderBatch.find(shaderFile);
		if (it != _customShaderBatch.cend())
			return it->second;

		std::string fullPath = ResourceManager::getInstance()->getResourcePath(shaderFile);

		ShaderBatch* ret = new ShaderBatch();

		// A .glslp preset is an INI-like list of shader passes followed by the
		// parameters those passes declare. A plain shader file is a one-pass batch.
		std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(fullPath));
		if (ext == ".glslp")
		{
			struct Preset
			{
				std::vector<std::string> shaders;
				std::map<std::string, std::string> parameters;
			} preset;

			es_shader_preset(
			    Utils::RustText::view(Utils::FileSystem::readAllText(fullPath)), &preset,
			    [](void* out, const uint8_t* data, size_t length)
			    { static_cast<Preset*>(out)->shaders.emplace_back(reinterpret_cast<const char*>(data), length); },
			    [](void* out, EsText name, EsText value)
			    { static_cast<Preset*>(out)->parameters[Utils::RustText::text(name)] = Utils::RustText::text(value); });

			const std::string path = Utils::FileSystem::getParent(fullPath);
			for (const auto& shader : preset.shaders)
			{
				ShaderProgram* customShader = getShaderProgram(Utils::FileSystem::resolveRelativePath(shader, path, true));
				if (customShader != nullptr)
					ret->push_back(customShader);
			}

			ret->parameters = preset.parameters;
		}
		else
		{
			ShaderProgram* customShader = getShaderProgram(fullPath);
			if (customShader != nullptr)
				ret->push_back(customShader);
		}

		_customShaderBatch[shaderFile] = ret;
		return ret;
	}

	void resetCustomShaders()
	{
		for (const auto& customShader : _customShaderBatch)
		{
			if (customShader.second != nullptr)
			{
				customShader.second->clear();
				delete customShader.second;
			}
		}

		_customShaderBatch.clear();

		for (const auto& customShader : _customShaders)
		{
			if (customShader.second != nullptr)
			{
				customShader.second->deleteProgram();
				delete customShader.second;
			}
		}

		_customShaders.clear();
	}

	bool GL3Renderer::shaderSupportsCornerSize(const std::string& shader)
	{
		ShaderProgram* customShader = getShaderProgram(shader);
		if (customShader == nullptr)
			customShader = &shaderProgramColorTexture;

		return customShader->supportsCornerRadius();
	}
}   // namespace Renderer
