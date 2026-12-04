#if defined(VERTEX)

#if __VERSION__ >= 130
#define COMPAT_VARYING out
#define COMPAT_ATTRIBUTE in
#define COMPAT_TEXTURE texture
#else
#define COMPAT_VARYING varying
#define COMPAT_ATTRIBUTE attribute
#define COMPAT_TEXTURE texture2D
#endif

uniform mat4 MVPMatrix;

COMPAT_ATTRIBUTE vec2 VertexCoord;
COMPAT_ATTRIBUTE vec2 TexCoord;
COMPAT_ATTRIBUTE vec4 COLOR;

COMPAT_VARYING vec2 v_tex;
COMPAT_VARYING vec4 v_col;

void main(void)
{
    gl_Position = MVPMatrix * vec4(VertexCoord.xy, 0.0, 1.0);
    v_tex       = TexCoord;
    v_col       = COLOR;
}

#elif defined(FRAGMENT)

#if __VERSION__ >= 130
#define COMPAT_VARYING in
#define COMPAT_TEXTURE texture
out vec4 FragColor;
#else
#define COMPAT_VARYING varying
#define COMPAT_TEXTURE texture2D
#define FragColor gl_FragColor
#endif

#ifdef GL_ES
precision mediump float;
precision mediump sampler2D;
#endif

#if __VERSION__ >= 300
#define TEX_ALPHA(tex, uv) texture(tex, uv).r
#else
#define TEX_ALPHA(tex, uv) texture2D(tex, uv).a
#endif

COMPAT_VARYING vec2 v_tex;
COMPAT_VARYING vec4 v_col;

uniform sampler2D u_tex;
uniform vec2      textureSize;
uniform float     outlineSize;
uniform vec4      outlineColor;
uniform vec2      shadowOffset;
uniform vec4      shadowColor;

float sampleAlpha(vec2 uv)
{
    return TEX_ALPHA(u_tex, clamp(uv, vec2(0.0), vec2(1.0)));
}

void main(void)
{
    const float twoPi = 6.28318530718;

    vec2 texel = 1.0 / textureSize;
    bool shadow = dot(shadowOffset, shadowOffset) > 0.25;
    vec2 center = v_tex - (shadow ? shadowOffset * texel : vec2(0.0));
    float radius = max(outlineSize, shadow ? 1.0 : 0.0);

    float alpha = sampleAlpha(center);

    // A small disk of taps gives a filled outline or a soft shadow. This is
    // much cheaper than drawing the whole text cache 8N+1 times.
    for (int i = 0; i < 8; ++i)
    {
        float angle = twoPi * float(i) / 8.0;
        vec2  dir = vec2(cos(angle), sin(angle));

        alpha = max(alpha, sampleAlpha(center + dir * radius * texel));
        alpha = max(alpha, sampleAlpha(center + dir * radius * 0.5 * texel));
    }

    vec4 color = shadow ? shadowColor : outlineColor;
    FragColor = vec4(color.rgb, color.a * alpha * v_col.a);
}

#endif
