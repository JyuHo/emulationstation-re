#pragma once
#ifndef ES_CORE_RENDERER_SHADER_RUST_H
#define ES_CORE_RENDERER_SHADER_RUST_H

// The values that a theme gives to a shader, as es-utils/src/gl knows them.

#include "es_rust_gl.h"
#include "utils/RustText.h"

#include <map>
#include <string>
#include <vector>

namespace Renderer
{
	// Valid as long as the texts are
	inline std::vector<EsGlParameter> toRust(const std::map<std::string, std::string>& parameters)
	{
		std::vector<EsGlParameter> list;
		list.reserve(parameters.size());
		for (const auto& [name, value] : parameters)
			list.push_back({ Utils::RustText::view(name), Utils::RustText::view(value) });
		return list;
	}
}   // namespace Renderer

#endif   // ES_CORE_RENDERER_SHADER_RUST_H
