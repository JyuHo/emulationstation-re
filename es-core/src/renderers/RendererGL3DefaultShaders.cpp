#include "RendererGL3Internal.h"

#include "ShaderInternal.h"
#include "Log.h"

namespace Renderer
{
	void setupDefaultShaders()
	{
#if defined(USE_GLES)
		SHADER_VERSION_STRING = "#version 300 es\n";
#else
		SHADER_VERSION_STRING = "#version 330 core\n";
#endif

		LOG(LogInfo) << "GLSL version preprocessor :     " << SHADER_VERSION_STRING;

		const std::string vertexCompatibility = R"=====(
			#if __VERSION__ >= 130
			#define COMPAT_ATTRIBUTE in
			#define COMPAT_VARYING out
			#else
			#define COMPAT_ATTRIBUTE attribute
			#define COMPAT_VARYING varying
			#endif
		)=====";

		const std::string fragmentCompatibility = R"=====(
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
		)=====";

		// vertex shader (no texture)
		std::string vertexSourceNoTexture =
		    SHADER_VERSION_STRING + vertexCompatibility +
		    R"=====(
			uniform   mat4 MVPMatrix;
			COMPAT_ATTRIBUTE vec2 VertexCoord;
			COMPAT_ATTRIBUTE vec4 COLOR;
			COMPAT_VARYING   vec4 v_col;
			void main(void)
			{
			    gl_Position = MVPMatrix * vec4(VertexCoord.xy, 0.0, 1.0);
			    v_col       = COLOR;
			}
			)=====";

		// fragment shader (no texture)
		std::string fragmentSourceNoTexture =
		    SHADER_VERSION_STRING + fragmentCompatibility +
		    R"=====(
			#ifdef GL_ES
			precision mediump float;
			#endif

			COMPAT_VARYING vec4 v_col;

			void main(void)
			{
			    FragColor = v_col;
			}
			)=====";

		// Compile each shader, link them to make a full program
		auto vertexShaderNoTexture = Shader::createShader(GL_VERTEX_SHADER, vertexSourceNoTexture);
		auto fragmentShaderColorNoTexture = Shader::createShader(GL_FRAGMENT_SHADER, fragmentSourceNoTexture);

		shaderProgramColorNoTexture.createShaderProgram(vertexShaderNoTexture, fragmentShaderColorNoTexture);

		// vertex shader (texture)
		std::string vertexSourceTexture =
		    SHADER_VERSION_STRING + vertexCompatibility +
		    R"=====(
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
			)=====";

		// fragment shader (texture)
		std::string fragmentSourceTexture =
		    SHADER_VERSION_STRING + fragmentCompatibility +
		    R"=====(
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
			)=====";

		// Compile each shader, link them to make a full program
		auto vertexShaderTexture = Shader::createShader(GL_VERTEX_SHADER, vertexSourceTexture);
		auto fragmentShaderColorTexture = Shader::createShader(GL_FRAGMENT_SHADER, fragmentSourceTexture);
		shaderProgramColorTexture.createShaderProgram(vertexShaderTexture, fragmentShaderColorTexture);

		// Common 4K artwork path: avoid saturation, rounded-corner, position-varying,
		// and dynamic-branch work when no effect requests those features.
		std::string vertexSourceTextureFast =
		    SHADER_VERSION_STRING + vertexCompatibility +
		    R"=====(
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
			)=====";

		std::string fragmentSourceTextureFast =
		    SHADER_VERSION_STRING + fragmentCompatibility +
		    R"=====(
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
			)=====";

		auto vertexShaderTextureFast = Shader::createShader(GL_VERTEX_SHADER, vertexSourceTextureFast);
		auto fragmentShaderColorTextureFast = Shader::createShader(GL_FRAGMENT_SHADER, fragmentSourceTextureFast);
		shaderProgramColorTextureFast.createShaderProgram(vertexShaderTextureFast, fragmentShaderColorTextureFast);

		// fragment shader (alpha texture)
		std::string fragmentSourceAlpha =
		    SHADER_VERSION_STRING + fragmentCompatibility +
		    R"=====(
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
			)=====";

		// The alpha fragment shader never reads v_pos.
		auto vertexShaderAlpha = Shader::createShader(GL_VERTEX_SHADER, vertexSourceTextureFast);
		auto fragmentShaderAlpha = Shader::createShader(GL_FRAGMENT_SHADER, fragmentSourceAlpha);

		shaderProgramAlpha.createShaderProgram(vertexShaderAlpha, fragmentShaderAlpha);

		useProgram(nullptr);

	}   // setupDefaultShaders
}   // namespace Renderer
