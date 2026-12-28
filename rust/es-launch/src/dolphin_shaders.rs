// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-dolphin, Copyright (c) 2026 The Batocera Team.

//! The effects that ES adds to Dolphin.

use crate::files::{write, At};
use std::io;
use std::path::Path;

/// One line out of two is a little darker
const SCANLINES: &str = r"
void main()
{
    vec4 color = Sample();
    float y = GetCoordinates().y * GetResolution().y;
    float line = 0.5 + 0.5 * cos(y * 3.14159265);
    color.rgb *= mix(1.0, line, 0.35);
    SetOutput(color);
}
";

/// The lines, the columns of the colors and the darker corners of an old television
const TELEVISION: &str = r"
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
";

/// The name for Dolphin of what the player chose. Empty for none, and another name is an effect of Dolphin.
pub fn name(chosen: &[u8]) -> &[u8] {
    match chosen {
        b"none" => b"",
        b"scanlines" => b"es-scanlines",
        b"crt" => b"es-crt",
        _ => chosen,
    }
}

/// Writes the effect, when it is one of ES
pub fn write_file(user: &Path, name: &[u8]) -> io::Result<()> {
    let (file, code) = match name {
        b"es-scanlines" => ("es-scanlines.glsl", SCANLINES),
        b"es-crt" => ("es-crt.glsl", TELEVISION),
        _ => return Ok(()),
    };
    write(&user.at("Shaders").at(file), code.as_bytes())
}
