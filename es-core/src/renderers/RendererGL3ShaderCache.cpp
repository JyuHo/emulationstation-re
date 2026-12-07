#include "Renderer_GL3.h"

#include "RendererGL3Internal.h"

#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <fstream>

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
			std::string path = Utils::FileSystem::getParent(fullPath);

			std::map<std::string, std::string> confMap;

			std::string line;
			std::ifstream systemConf(fullPath);
			if (systemConf && systemConf.is_open())
			{
				while (std::getline(systemConf, line))
				{
					size_t idx = line.find('=');
					if (idx == std::string::npos || line.find('#') == 0 || line.find(';') == 0)
						continue;

					std::string key = Utils::String::trim(line.substr(0, idx));
					std::string value = Utils::String::trim(Utils::String::replace(line.substr(idx + 1), "\"", ""));
					if (!key.empty() && !value.empty())
						confMap[key] = value;
				}
				systemConf.close();
			}

			int count = 0;

			auto it = confMap.find("shaders");
			if (it != confMap.cend())
				count = Utils::String::toInteger(it->second);

			for (int i = 0; i < count; i++)
			{
				std::string name = "shader";
				name += std::to_string(i);

				it = confMap.find(name);
				if (it == confMap.cend())
					continue;

				std::string relative = it->second;
				if (!Utils::String::startsWith(relative, ":") && !Utils::String::startsWith(relative, "/") && !Utils::String::startsWith(relative, "."))
					relative.insert(0, "./");

				std::string full = Utils::FileSystem::resolveRelativePath(relative, path, true);

				ShaderProgram* customShader = getShaderProgram(full);
				if (customShader != nullptr)
					ret->push_back(customShader);
			}

			it = confMap.find("parameters");
			if (it != confMap.cend())
			{
				for (const auto& prm : Utils::String::split(it->second, ';', true))
				{
					it = confMap.find(prm);
					if (it != confMap.cend())
						ret->parameters[prm] = it->second;
				}
			}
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
