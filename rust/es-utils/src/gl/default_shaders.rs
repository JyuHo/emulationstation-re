//! The shaders of ES itself.

use super::api::{name, Gl, Host};
use super::program::{compile, Program};

/// Colors without a texture.
pub const PLAIN: usize = 0;
/// A texture, with all that the themes can ask.
pub const FULL: usize = 1;
/// A texture alone: the most used, so nothing useless is computed.
pub const TEXTURE: usize = 2;
/// A texture that only tells how opaque it is, for the letters.
pub const ALPHA: usize = 3;
pub const COUNT: usize = 4;

pub fn load(gl: &impl Gl, host: &impl Host, version: &str) -> Vec<Program> {
    let programs: [[&str; 2]; COUNT] = [
        [VERTEX_PLAIN, FRAGMENT_PLAIN],
        [VERTEX_FULL, FRAGMENT_FULL],
        [VERTEX_TEXTURE, FRAGMENT_TEXTURE],
        [VERTEX_TEXTURE, FRAGMENT_ALPHA],
    ];
    let load = |[vertex, fragment]: [&str; 2]| {
        let part = |kind, start: &str, code: &str| {
            compile(gl, host, kind, [version, start, code].concat().as_bytes())
        };
        let shaders = [
            part(name::VERTEX_SHADER, VERTEX, vertex),
            part(name::FRAGMENT_SHADER, FRAGMENT, fragment),
        ];
        Program::link(gl, host, shaders).unwrap_or_default()
    };
    programs.map(load).into()
}

/// What the vertex shaders start with.
const VERTEX: &str = "\
#if __VERSION__ >= 130
#define COMPAT_ATTRIBUTE in
#define COMPAT_VARYING out
#else
#define COMPAT_ATTRIBUTE attribute
#define COMPAT_VARYING varying
#endif
";

/// What the fragment shaders start with.
const FRAGMENT: &str = "\
#if __VERSION__ >= 130
#define COMPAT_VARYING in
#define COMPAT_TEXTURE texture
#ifdef GL_ES
out mediump vec4 FragColor;
#else
out vec4 FragColor;
#endif
#else
#define COMPAT_VARYING varying
#define COMPAT_TEXTURE texture2D
#define FragColor gl_FragColor
#endif
#if __VERSION__ >= 300
#define COMPAT_ALPHA(value) value.r
#else
#define COMPAT_ALPHA(value) value.a
#endif
";

const VERTEX_PLAIN: &str = "\
uniform   mat4 MVPMatrix;
COMPAT_ATTRIBUTE vec2 VertexCoord;
COMPAT_ATTRIBUTE vec4 COLOR;
COMPAT_VARYING   vec4 v_col;
void main(void)
{
    gl_Position = MVPMatrix * vec4(VertexCoord.xy, 0.0, 1.0);
    v_col       = COLOR;
}
";

const FRAGMENT_PLAIN: &str = "\
#ifdef GL_ES
precision mediump float;
#endif

COMPAT_VARYING vec4 v_col;

void main(void)
{
    FragColor = v_col;
}
";

const VERTEX_FULL: &str = "\
uniform   mat4 MVPMatrix;
COMPAT_ATTRIBUTE vec2 VertexCoord;
COMPAT_ATTRIBUTE vec2 TexCoord;
COMPAT_ATTRIBUTE vec4 COLOR;
COMPAT_VARYING   vec2 v_tex;
COMPAT_VARYING   vec4 v_col;
COMPAT_VARYING   vec2 v_pos;

void main(void)
{
    gl_Position = MVPMatrix * vec4(VertexCoord.xy, 0.0, 1.0);
    v_tex       = TexCoord;
    v_col       = COLOR;
    v_pos       = VertexCoord;
}
";

/// Changes the saturation and cuts the corners.
const FRAGMENT_FULL: &str = "\
#ifdef GL_ES
precision mediump float;
precision mediump sampler2D;
#endif

COMPAT_VARYING vec4 v_col;
COMPAT_VARYING vec2 v_tex;
COMPAT_VARYING vec2 v_pos;

uniform sampler2D u_tex;
uniform vec2      outputSize;
uniform vec2      outputOffset;
uniform float     saturation;
uniform float     es_cornerRadius;

void main(void)
{
    vec4 clr = COMPAT_TEXTURE(u_tex, v_tex);

    if (saturation != 1.0) {
        vec3 gray = vec3(dot(clr.rgb, vec3(0.34, 0.55, 0.11)));
        vec3 blend = mix(gray, clr.rgb, saturation);
        clr = vec4(blend, clr.a);
    }

    if (es_cornerRadius != 0.0) {
        vec2 pos = abs(v_pos - outputOffset);
        vec2 middle = vec2(abs(outputSize.x), abs(outputSize.y)) / 2.0;
        vec2 center = abs(v_pos - outputOffset - middle);
        vec2 q = center - middle + es_cornerRadius;
        float distance = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - es_cornerRadius;

        if (distance > 0.0) {
            discard;
        }
        else if (pos.x >= 1.0 && pos.y >= 1.0 && pos.x <= outputSize.x - 1.0 && pos.y <= outputSize.y - 1.0) {
            float pixelValue = 1.0 - smoothstep(-0.75, 0.5, distance);
            clr.a *= pixelValue;
        }
    }

    FragColor = clr * v_col;
}
";

const VERTEX_TEXTURE: &str = "\
uniform   mat4 MVPMatrix;
COMPAT_ATTRIBUTE vec2 VertexCoord;
COMPAT_ATTRIBUTE vec2 TexCoord;
COMPAT_ATTRIBUTE vec4 COLOR;
COMPAT_VARYING   vec2 v_tex;
COMPAT_VARYING   vec4 v_col;

void main(void)
{
    gl_Position = MVPMatrix * vec4(VertexCoord.xy, 0.0, 1.0);
    v_tex       = TexCoord;
    v_col       = COLOR;
}
";

const FRAGMENT_TEXTURE: &str = "\
#ifdef GL_ES
precision mediump float;
precision mediump sampler2D;
#endif

COMPAT_VARYING vec4 v_col;
COMPAT_VARYING vec2 v_tex;
uniform sampler2D u_tex;

void main(void)
{
    FragColor = COMPAT_TEXTURE(u_tex, v_tex) * v_col;
}
";

const FRAGMENT_ALPHA: &str = "\
#ifdef GL_ES
precision mediump float;
precision mediump sampler2D;
#endif

COMPAT_VARYING vec4 v_col;
COMPAT_VARYING vec2 v_tex;
uniform sampler2D u_tex;

void main(void)
{
    float alpha = COMPAT_ALPHA(COMPAT_TEXTURE(u_tex, v_tex));
    FragColor = vec4(1.0, 1.0, 1.0, alpha) * v_col;
}
";
