// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-dolphin, Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/dolphin_shaders.rs replaced.
#include "reference/DolphinShaders.h"

#include "util/Files.h"

namespace es::launcher::reference
{
	namespace fs = std::filesystem;

	namespace
	{
		// A light scanline overlay: one darker line every other pixel, mixed softly so
		// that text stays readable. Dolphin shaders sample the image and set the output.
		constexpr const char* SCANLINES_SHADER = R"GLSL(
void main()
{
    vec4 color = Sample();
    float y = GetCoordinates().y * GetResolution().y;
    float line = 0.5 + 0.5 * cos(y * 3.14159265);
    color.rgb *= mix(1.0, line, 0.35);
    SetOutput(color);
}
)GLSL";

		// A CRT look: scanlines, a three-column aperture grille and a slight vignette.
		constexpr const char* CRT_SHADER = R"GLSL(
void main()
{
    vec4 color = Sample();
    vec2 uv = GetCoordinates().xy;
    vec2 px = uv * GetResolution();

    float scan = 0.5 + 0.5 * cos(px.y * 3.14159265);
    color.rgb *= mix(1.0, scan, 0.30);

    float column = mod(floor(px.x), 3.0);
    vec3 mask = column < 1.0 ? vec3(1.0, 0.85, 0.85)
              : column < 2.0 ? vec3(0.85, 1.0, 0.85)
                             : vec3(0.85, 0.85, 1.0);
    color.rgb *= mask;

    vec2 edge = uv - 0.5;
    color.rgb *= 1.0 - dot(edge, edge) * 0.20;
    SetOutput(color);
}
)GLSL";
	}   // namespace

	std::string shaderName(const std::string& value)
	{
		if (value.empty() || value == "none")
			return "";
		if (value == "scanlines")
			return "es-scanlines";
		if (value == "crt")
			return "es-crt";
		return value;
	}

	void writeShader(const fs::path& user, const std::string& name)
	{
		const char* code = nullptr;
		if (name == "es-scanlines")
			code = SCANLINES_SHADER;
		else if (name == "es-crt")
			code = CRT_SHADER;

		if (code == nullptr)
			return;

		const fs::path directory = user / "Shaders";
		fs::create_directories(directory);
		util::writeFileAtomically(directory / (name + ".glsl"), code);
	}
}   // namespace es::launcher::reference
