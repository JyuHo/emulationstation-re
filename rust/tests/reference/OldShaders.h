#pragma once
// The C++ code that es-utils/src/shaders.rs replaced: parts of ShaderCompiler.cpp, ShaderCustomUniforms.cpp,
// RendererGL3ShaderCache.cpp and RendererGL3PostProcess.cpp, and Vector4f::parseString. HtmlColor::parse and the numbers
// have their own tests: they are the ones of Rust here.

#include "es_rust.h"
#include "es_rust_theme.h"

#include <array>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>
#include <vector>

struct EsEffectArea
{
	int32_t x, y, width, height, pictureWidth, pictureHeight;
};

namespace OldShaders
{
	using Numbers = std::array<float, 4>;

	inline EsText view(const std::string& text)
	{
		return { reinterpret_cast<const uint8_t*>(text.data()), text.size() };
	}

	inline std::string appendVersionAndType(const std::string& shaderCode, const std::string& customDefines, const std::string& defaultVersion)
	{
		auto pos = shaderCode.find("#version");
		if (pos != std::string::npos)
		{
			auto next = shaderCode.find('\n', pos);
			if (next != std::string::npos && next + 1 < shaderCode.length())
				return shaderCode.substr(0, next + 1) + customDefines + "\n" + shaderCode.substr(next + 1);
		}

		return defaultVersion + customDefines + "\n" + shaderCode;
	}

	inline float parseNextFloat(const char*& str)
	{
		while (*str == ' ')
			str++;

		bool neg = false;
		if (*str == '-')
		{
			neg = true;
			++str;
		}
		else if (*str == '+')
			++str;

		int64_t value = 0;
		for (; *str && *str != '.' && *str != ' '; str++)
		{
			if (*str < '0' || *str > '9')
				return 0;

			value *= 10;
			value += *str - '0';
		}

		if (*str == '.')
		{
			str++;

			int64_t decimal = 0, weight = 1;

			for (; *str && *str != ' '; str++)
			{
				if (*str < '0' || *str > '9')
					return 0;

				decimal *= 10;
				decimal += *str - '0';
				weight *= 10;
			}

			float ret = value + (decimal / (float)weight);
			return neg ? -ret : ret;
		}

		return neg ? -value : value;
	}

	inline Numbers parseString(const std::string& _input)
	{
		const char* str = _input.c_str();

		int count = 0;

		float arr[4];
		for (int i = 0; i < 4; i++)
		{
			while (*str == ' ')
				str++;
			if (*str == '\0')
				break;

			arr[i] = parseNextFloat(str);
			count++;
		}

		if (count == 4)
			return { arr[0], arr[1], arr[2], arr[3] };

		if (count == 1)
			return { arr[0], arr[0], arr[0], arr[0] };

		if (count == 2)
			return { arr[0], arr[1], arr[0], arr[1] };

		return { 0, 0, 0, 0 };
	}

	inline Numbers fourNumbers(const std::string& value)
	{
		uint32_t clr = 0;
		if (value != "0" && value != "1" && value.find(' ') == std::string::npos && value.find('.') == std::string::npos)
			es_color_parse(view(value), &clr);
		else if (value.find(".00") != std::string::npos)
			clr = static_cast<std::uint32_t>(es_text_to_double(view(value)));
		else
			return parseString(value);

		unsigned char red = static_cast<unsigned char>((clr >> 24u) & 0xFFu);
		unsigned char green = static_cast<unsigned char>((clr >> 16u) & 0xFFu);
		unsigned char blue = static_cast<unsigned char>((clr >> 8u) & 0xFFu);
		unsigned char alpha = static_cast<unsigned char>(clr & 0xFFu);
		return { red / 255.0f, green / 255.0f, blue / 255.0f, alpha / 255.0f };
	}

	inline std::string trim(const std::string& text)
	{
		const size_t first = text.find_first_not_of(" \t\r\n");
		return first == std::string::npos ? "" : text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
	}

	struct Preset
	{
		std::vector<std::string> shaders;
		std::map<std::string, std::string> parameters;
	};

	inline Preset preset(const std::string& file)
	{
		Preset ret;
		std::map<std::string, std::string> confMap;
		std::string line;
		std::istringstream systemConf(file);
		while (std::getline(systemConf, line))
		{
			size_t idx = line.find('=');
			if (idx == std::string::npos || line.find('#') == 0 || line.find(';') == 0)
				continue;

			std::string key = trim(line.substr(0, idx));
			std::string value = line.substr(idx + 1);
			std::erase(value, '"');
			value = trim(value);
			if (!key.empty() && !value.empty())
				confMap[key] = value;
		}

		int count = 0;
		auto it = confMap.find("shaders");
		if (it != confMap.cend())
			count = es_text_to_integer(view(it->second));

		for (int i = 0; i < count; i++)
		{
			it = confMap.find("shader" + std::to_string(i));
			if (it == confMap.cend())
				continue;

			std::string relative = it->second;
			if (relative[0] != ':' && relative[0] != '/' && relative[0] != '.')
				relative.insert(0, "./");
			ret.shaders.push_back(relative);
		}

		it = confMap.find("parameters");
		if (it != confMap.cend())
		{
			std::istringstream names(it->second);
			std::string prm;
			while (std::getline(names, prm, ';'))
			{
				it = confMap.find(prm);
				if (it != confMap.cend())
					ret.parameters[prm] = it->second;
			}
		}
		return ret;
	}

	inline bool area(const float (&place)[4], float textureScale, EsEffectArea& area)
	{
		int x = place[0];
		int y = place[1];
		int w = place[2];
		int h = place[3];

		if (y < 0)
		{
			h += y;
			y = 0;
			if (h <= 0)
				return false;
		}

		if (x < 0)
		{
			w += x;
			x = 0;
			if (w <= 0)
				return false;
		}

		int tw = w / textureScale;
		int th = h / textureScale;
		area = { x, y, w, h, tw, th };
		return true;
	}

	inline float blur(const std::string& value)
	{
		float textureScale = es_text_to_float(view(value)) / 5.0f;
		if (textureScale < 1.0f)
			textureScale = 1.0f;
		return textureScale;
	}

	inline void corners(const EsEffectArea& area, bool isTurned, float (&vertices)[4][4])
	{
		const int x = area.x, y = area.y, w = area.width, h = area.height;
		const float straight[4][4] = {
			{ (float)x, (float)y, 0.0f, 1.0f }, { (float)x, (float)y + h, 0.0f, 0.0f }, { (float)x + w, (float)y, 1.0f, 1.0f }, { (float)x + w, (float)y + h, 1.0f, 0.0f }
		};
		const float turned[4][4] = {
			{ (float)x, (float)y, 1.0f, 0.0f }, { (float)x, (float)y + h, 1.0f, 1.0f }, { (float)x + w, (float)y, 0.0f, 0.0f }, { (float)x + w, (float)y + h, 0.0f, 1.0f }
		};
		for (int i = 0; i < 16; ++i)
			vertices[i / 4][i % 4] = isTurned ? turned[i / 4][i % 4] : straight[i / 4][i % 4];
	}
}   // namespace OldShaders
