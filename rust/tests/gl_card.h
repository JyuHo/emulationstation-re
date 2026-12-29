#pragma once
// A graphics card for the tests: it draws nothing, but it knows what each drawing would show. Its functions are those of
// OpenGL, so the test must not be linked with a real one.

#define GL_GLEXT_PROTOTYPES 1
#include <SDL3/SDL_opengl.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

struct Card
{
	struct Texture
	{
		std::map<GLenum, GLint> parameters;
		GLenum format = 0;
		int levels = 0, width = 0, height = 0;
		uint64_t content = 0;
	};
	struct Shader
	{
		GLenum type;
		std::string code;
		bool isCompiled = false;
	};
	struct Program
	{
		std::vector<std::string> code;
		std::vector<std::pair<std::string, GLenum>> uniforms;
		std::vector<std::string> attributes;
		std::map<std::string, std::string> values;
		bool isLinked = false;
	};
	struct Attribute
	{
		bool isEnabled = false;
		GLuint buffer = 0;
		GLint count = 0;
		GLenum type = 0;
		GLsizei step = 0;
		size_t offset = 0;
	};
	struct Array
	{
		std::map<GLuint, Attribute> attributes;
		GLuint indices = 0;
	};

	unsigned int seed = 0;
	int troubles = 0;   // one call out of how many has a problem, or 0
	int major = 4, minor = 6;
	std::set<std::string> missing;

	std::vector<std::string> events;
	std::map<std::string, int> calls;
	GLenum error = GL_NO_ERROR;
	std::map<GLuint, std::vector<unsigned char>> buffers;
	std::map<GLuint, Texture> textures;
	std::map<GLuint, GLuint> framebuffers;   // the texture of each one
	std::map<GLuint, Shader> shaders;
	std::map<GLuint, Program> programs;
	std::map<GLuint, Array> arrays;
	std::set<uintptr_t> fences;
	std::map<std::string, GLuint> last;   // names that were given
	std::map<GLenum, GLuint> bound;
	std::set<GLenum> enabled;
	std::string blend, scissor, viewport, stencil, clearing;
	bool isColored = true;
	uint64_t window = 1;
	std::vector<unsigned char> mapped;
	size_t mappedStart = 0;

	static uint64_t mix(uint64_t hash, const void* data, size_t size)
	{
		const auto* bytes = static_cast<const unsigned char*>(data);
		for (size_t i = 0; i < size; ++i)
			hash = (hash ^ bytes[i]) * 0x100000001b3ULL;
		return hash;
	}
	static uint64_t mix(uint64_t hash, const std::string& text) { return mix(hash, text.data(), text.size()); }

	void event(const std::string& text) { events.push_back(text); }
	void bad(const std::string& what) { event("BAD " + what); }

	// Always the same calls, for the same seed
	int trouble(const char* function)
	{
		const int call = ++calls[function];
		if (troubles == 0)
			return 0;
		uint64_t hash = mix(mix(0xcbf29ce484222325ULL + seed, function, strlen(function)), &call, sizeof(call));
		hash ^= hash >> 29;
		return hash % static_cast<unsigned int>(troubles) == 0 ? 1 + static_cast<int>((hash >> 40) % 3) : 0;
	}
	GLuint name(const char* kind) { return ++last[kind]; }

	std::string blending() const { return enabled.count(GL_BLEND) != 0 ? blend : "none"; }
	std::string target(GLenum which)
	{
		const GLuint framebuffer = bound[which];
		return framebuffer == 0 ? "window" : "texture " + std::to_string(framebuffers[framebuffer]);
	}
	uint64_t& pixels(GLenum which)
	{
		const GLuint framebuffer = bound[which];
		return framebuffer == 0 ? window : textures[framebuffers[framebuffer]].content;
	}

	std::string state()
	{
		std::ostringstream out;
		out << " blend " << blending() << " scissor " << (enabled.count(GL_SCISSOR_TEST) != 0 ? scissor : "none") << " viewport " << viewport
		    << " stencil " << (enabled.count(GL_STENCIL_TEST) != 0 ? stencil : "none") << (isColored ? "" : " no color") << " on " << target(GL_DRAW_FRAMEBUFFER);
		return out.str();
	}

	void draw(GLenum mode, const std::vector<size_t>& corners)
	{
		std::ostringstream out;
		out << "draw " << mode << " x" << corners.size();
		const GLuint current = bound[GL_CURRENT_PROGRAM];
		Array& array = arrays[bound[GL_VERTEX_ARRAY]];
		if (current == 0 || programs.count(current) == 0)
			return bad("no program");
		Program& program = programs[current];

		for (size_t i = 0; i < program.attributes.size(); ++i)
		{
			const Attribute& attribute = array.attributes[static_cast<GLuint>(i)];
			const auto& buffer = buffers[attribute.buffer];
			const size_t size = attribute.type == GL_FLOAT ? attribute.count * sizeof(float) : attribute.count;
			uint64_t hash = 7;
			for (const size_t corner : corners)
			{
				const size_t start = corner * attribute.step + attribute.offset;
				if (!attribute.isEnabled || start + size > buffer.size())
					return bad("corner out of the memory");
				hash = mix(hash, buffer.data() + start, size);
			}
			out << ' ' << program.attributes[i] << '=' << hash;
		}
		uint64_t code = 3;
		for (const std::string& part : program.code)
			code = mix(code, part);
		out << " program " << code;
		for (const auto& [name, value] : program.values)
			out << ' ' << name << '=' << value;

		const GLuint texture = bound[GL_TEXTURE_2D];
		out << " texture " << texture;
		if (texture != 0)
		{
			for (const auto& [name, value] : textures[texture].parameters)
				out << ' ' << name << ':' << value;
			out << " content " << textures[texture].content;
		}
		out << state();
		uint64_t& there = pixels(GL_DRAW_FRAMEBUFFER);
		there = mix(there, out.str());
		event(out.str());
	}

	std::string left() const
	{
		std::ostringstream out;
		out << buffers.size() << " buffers " << textures.size() << " textures " << framebuffers.size() << " framebuffers " << shaders.size() << " shaders "
		    << programs.size() << " programs " << arrays.size() << " arrays " << fences.size() << " fences";
		return out.str();
	}

	// `uniform vec2 size;`, `COMPAT_ATTRIBUTE vec2 VertexCoord;`
	static void readNames(const std::string& code, Program& program)
	{
		static std::map<std::string, std::vector<std::array<std::string, 3>>> known;
		if (known.count(code) == 0)
		{
			static const std::regex line("(uniform|COMPAT_ATTRIBUTE|attribute)\\s+(\\w+)\\s+(\\w+)\\s*;");
			for (std::sregex_iterator it(code.begin(), code.end(), line), end; it != end; ++it)
				known[code].push_back({ (*it)[1], (*it)[2], (*it)[3] });
		}
		static const std::map<std::string, GLenum> TYPES = { { "int", GL_INT }, { "float", GL_FLOAT }, { "vec2", GL_FLOAT_VEC2 }, { "vec3", GL_FLOAT_VEC3 }, { "vec4", GL_FLOAT_VEC4 }, { "bool", GL_BOOL }, { "mat4", GL_FLOAT_MAT4 }, { "sampler2D", GL_SAMPLER_2D } };
		for (const auto& [what, type, name] : known[code])
		{
			if (what != "uniform")
			{
				if (std::find(program.attributes.begin(), program.attributes.end(), name) == program.attributes.end())
					program.attributes.push_back(name);
			}
			else if (std::none_of(program.uniforms.begin(), program.uniforms.end(), [&, name = name](const auto& one)
			             { return one.first == name; }))
				program.uniforms.emplace_back(name, TYPES.at(type));
		}
	}

	void set(GLint place, const std::string& kind, const float* numbers, int count)
	{
		const GLuint current = bound[GL_CURRENT_PROGRAM];
		if (current == 0 || place < 0 || static_cast<size_t>(place) >= programs[current].uniforms.size())
			return bad("uniform");
		std::ostringstream out;
		out << kind;
		for (int i = 0; i < count; ++i)
			out << ',' << std::hexfloat << numbers[i];
		programs[current].values[programs[current].uniforms[place].first] = out.str();
	}
};

inline Card* card = nullptr;

// A copy of the texts, as the driver gives them: cut at the size, with a zero
inline void giveText(const std::string& text, GLsizei size, GLsizei* length, GLchar* out)
{
	const size_t count = std::min(text.size(), static_cast<size_t>(std::max(size - 1, 0)));
	memcpy(out, text.data(), count);
	out[count] = 0;
	if (length != nullptr)
		*length = static_cast<GLsizei>(count);
}

template <typename Map>
void giveNames(Map& map, const char* kind, GLsizei count, GLuint* names)
{
	for (GLsizei i = 0; i < count; ++i)
	{
		names[i] = card->name(kind);
		map[names[i]];
	}
}

template <typename Map>
void takeNames(Map& map, const char* kind, GLsizei count, const GLuint* names)
{
	for (GLsizei i = 0; i < count; ++i)
	{
		if (map.erase(names[i]) == 0)
			card->bad(std::string("deleted twice: ") + kind);
	}
}

// Every function that ES uses, for its table
#define CARD_FUNCTIONS(X)                                                                                                                                              \
	X(glGetError) X(glGetString) X(glGetStringi) X(glGetIntegerv) X(glEnable) X(glDisable) X(glBlendFuncSeparate) X(glScissor) X(glViewport) X(glClearColor)           \
	X(glClearStencil) X(glClear) X(glColorMask) X(glStencilFunc) X(glStencilOp) X(glActiveTexture) X(glPixelStorei) X(glGenBuffers) X(glDeleteBuffers)                 \
	X(glBindBuffer) X(glBufferData) X(glBufferSubData) X(glMapBufferRange) X(glUnmapBuffer) X(glFenceSync) X(glClientWaitSync) X(glDeleteSync) X(glGenTextures)        \
	X(glDeleteTextures) X(glBindTexture) X(glTexParameteri) X(glTexImage2D) X(glTexSubImage2D) X(glGenerateMipmap) X(glGenFramebuffers) X(glDeleteFramebuffers)        \
	X(glBindFramebuffer) X(glFramebufferTexture2D) X(glCheckFramebufferStatus) X(glBlitFramebuffer) X(glReadPixels) X(glCreateShader) X(glShaderSource)                \
	X(glCompileShader) X(glGetShaderiv) X(glGetShaderInfoLog) X(glDeleteShader) X(glCreateProgram) X(glAttachShader) X(glLinkProgram) X(glGetProgramiv)                \
	X(glGetProgramInfoLog) X(glDeleteProgram) X(glUseProgram) X(glGetAttribLocation) X(glGetUniformLocation) X(glGetActiveUniform) X(glUniform1i) X(glUniform1f)       \
	X(glUniform2f) X(glUniform4f) X(glUniformMatrix4fv) X(glGenVertexArrays) X(glDeleteVertexArrays) X(glBindVertexArray) X(glVertexAttribPointer)                     \
	X(glEnableVertexAttribArray) X(glDrawArrays) X(glDrawElements) X(glInvalidateFramebuffer) X(glTexStorage2D)

extern "C"
{
	GLenum glGetError() { return std::exchange(card->error, GL_NO_ERROR); }

	const GLubyte* glGetString(GLenum name)
	{
		static const std::map<GLenum, const char*> TEXTS = { { GL_VENDOR, "A vendor" }, { GL_RENDERER, "A card" }, { GL_VERSION, "4.6 of the tests" } };
		const auto it = TEXTS.find(name);
		return it == TEXTS.end() ? nullptr : reinterpret_cast<const GLubyte*>(it->second);
	}
	const GLubyte* glGetStringi(GLenum, GLuint index)
	{
		static const char* const NAMES[] = { "GL_ARB_one", nullptr, "GL_KHR_debug" };
		return reinterpret_cast<const GLubyte*>(NAMES[index]);
	}
	void glGetIntegerv(GLenum name, GLint* value)
	{
		if (name == GL_NUM_EXTENSIONS)
			*value = card->minor % 2 == 0 ? 3 : 2;
		else if (card->major < 3)
			card->error = GL_INVALID_ENUM;
		else
			*value = name == GL_MAJOR_VERSION ? card->major : card->minor;
	}

	void glEnable(GLenum what) { card->enabled.insert(what); }
	void glDisable(GLenum what) { card->enabled.erase(what); }
	void glBlendFuncSeparate(GLenum a, GLenum b, GLenum c, GLenum d) { card->blend = std::to_string(a) + '-' + std::to_string(b) + '-' + std::to_string(c) + '-' + std::to_string(d); }
	void glScissor(GLint x, GLint y, GLsizei w, GLsizei h) { card->scissor = std::to_string(x) + ',' + std::to_string(y) + ',' + std::to_string(w) + ',' + std::to_string(h); }
	void glViewport(GLint x, GLint y, GLsizei w, GLsizei h) { card->viewport = std::to_string(x) + ',' + std::to_string(y) + ',' + std::to_string(w) + ',' + std::to_string(h); }
	void glClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a) { card->clearing = std::to_string(r + g + b) + '-' + std::to_string(a); }
	void glClearStencil(GLint value) { card->event("clear stencil with " + std::to_string(value)); }
	void glClear(GLbitfield what)
	{
		const std::string text = "clear " + std::to_string(what) + " with " + card->clearing + card->state();
		card->event(text);
		if ((what & GL_COLOR_BUFFER_BIT) != 0)
			card->pixels(GL_DRAW_FRAMEBUFFER) = Card::mix(1, text);
	}
	void glColorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a) { card->isColored = r != 0 && g != 0 && b != 0 && a != 0; }
	void glStencilFunc(GLenum function, GLint value, GLuint mask) { card->stencil = std::to_string(function) + '-' + std::to_string(value) + '-' + std::to_string(mask) + card->stencil.substr(std::min(card->stencil.size(), card->stencil.find(' '))); }
	void glStencilOp(GLenum a, GLenum b, GLenum c) { card->stencil = card->stencil.substr(0, card->stencil.find(' ')) + ' ' + std::to_string(a) + '-' + std::to_string(b) + '-' + std::to_string(c); }
	void glActiveTexture(GLenum unit) { card->event("texture unit " + std::to_string(unit)); }
	void glPixelStorei(GLenum name, GLint value) { card->event("pixels " + std::to_string(name) + ' ' + std::to_string(value)); }

	void glGenBuffers(GLsizei count, GLuint* names)
	{
		giveNames(card->buffers, "buffer", count, names);
		if (count == 1 && card->calls["glGenBuffers"]++ == 1 && card->seed % 7 == 0)
		{
			card->buffers.erase(names[0]);
			names[0] = 0;   // the one of the indices
		}
	}
	void glDeleteBuffers(GLsizei count, const GLuint* names) { takeNames(card->buffers, "buffer", count, names); }
	void glBindBuffer(GLenum target, GLuint buffer)
	{
		if (buffer != 0 && card->buffers.count(buffer) == 0)
			card->bad("buffer");
		if (target == GL_ELEMENT_ARRAY_BUFFER)
			card->arrays[card->bound[GL_VERTEX_ARRAY]].indices = buffer;
		card->bound[target] = buffer;
	}
	static std::vector<unsigned char>& boundBuffer(GLenum target) { return card->buffers[target == GL_ELEMENT_ARRAY_BUFFER ? card->arrays[card->bound[GL_VERTEX_ARRAY]].indices : card->bound[target]]; }
	void glBufferData(GLenum target, GLsizeiptr size, const void* data, GLenum usage)
	{
		auto& buffer = boundBuffer(target);
		buffer.assign(size, 0xAB);
		if (data != nullptr)
			memcpy(buffer.data(), data, size);
		card->event("memory " + std::to_string(size) + ' ' + std::to_string(usage));
		if (target == GL_ELEMENT_ARRAY_BUFFER && card->seed % 7 == 1)
			card->error = GL_OUT_OF_MEMORY;
	}
	void glBufferSubData(GLenum target, GLintptr start, GLsizeiptr size, const void* data)
	{
		auto& buffer = boundBuffer(target);
		if (static_cast<size_t>(start + size) > buffer.size())
			return card->bad("write out of the memory");
		memcpy(buffer.data() + start, data, size);
	}
	void* glMapBufferRange(GLenum target, GLintptr start, GLsizeiptr size, GLbitfield access)
	{
		const std::string which = target == GL_ARRAY_BUFFER ? "corners" : "pixels";
		if (static_cast<size_t>(start + size) > boundBuffer(target).size())
			card->bad("lent out of the memory");
		if (card->trouble(("map " + which).c_str()) != 0)
		{
			card->error = GL_OUT_OF_MEMORY;
			return nullptr;
		}
		card->event("lend " + which + ' ' + std::to_string(access));
		card->mapped.assign(size, 0xCD);
		card->mappedStart = start;
		return card->mapped.data();
	}
	GLboolean glUnmapBuffer(GLenum target)
	{
		if (card->trouble("unmap") != 0)
			return GL_FALSE;
		std::copy(card->mapped.begin(), card->mapped.end(), boundBuffer(target).begin() + static_cast<ptrdiff_t>(card->mappedStart));
		return GL_TRUE;
	}
	GLsync glFenceSync(GLenum, GLbitfield)
	{
		if (card->trouble("fence") != 0)
			return nullptr;
		const uintptr_t fence = card->name("fence");
		card->fences.insert(fence);
		return reinterpret_cast<GLsync>(fence);
	}
	GLenum glClientWaitSync(GLsync fence, GLbitfield, GLuint64)
	{
		if (card->fences.count(reinterpret_cast<uintptr_t>(fence)) == 0)
			card->bad("fence");
		static const GLenum STATES[] = { GL_ALREADY_SIGNALED, GL_CONDITION_SATISFIED, GL_WAIT_FAILED, GL_TIMEOUT_EXPIRED };
		const GLenum state = card->troubles == 0 ? GL_TIMEOUT_EXPIRED : STATES[(card->calls["wait"]++ * 7 + card->seed) % 4];
		if (state == GL_WAIT_FAILED)
			card->error = GL_INVALID_VALUE;
		return state;
	}
	void glDeleteSync(GLsync fence)
	{
		if (card->fences.erase(reinterpret_cast<uintptr_t>(fence)) == 0)
			card->bad("fence deleted twice");
	}

	void glGenTextures(GLsizei count, GLuint* names)
	{
		if (card->trouble("texture") != 0)
			names[0] = 0;
		else
			giveNames(card->textures, "texture", count, names);
	}
	void glDeleteTextures(GLsizei count, const GLuint* names)
	{
		takeNames(card->textures, "texture", count, names);
		for (GLsizei i = 0; i < count; ++i)
		{
			if (card->bound[GL_TEXTURE_2D] == names[i])
				card->bound[GL_TEXTURE_2D] = 0;
		}
	}
	void glBindTexture(GLenum, GLuint texture)
	{
		// ES can bind one that it destroyed: OpenGL then makes a new one, that is empty
		card->bound[GL_TEXTURE_2D] = texture;
		if (texture != 0 && card->textures.count(texture) == 0)
			card->textures[texture] = {};
	}
	static Card::Texture& boundTexture() { return card->textures[card->bound[GL_TEXTURE_2D]]; }
	void glTexParameteri(GLenum, GLenum name, GLint value)
	{
		if (name == GL_TEXTURE_MAX_LEVEL)
			boundTexture().levels = value + 1;
		else
			boundTexture().parameters[name] = value;
	}
	static void describe(Card::Texture& texture)
	{
		texture.content = Card::mix(5, std::to_string(texture.levels) + ' ' + std::to_string(texture.format) + ' ' + std::to_string(texture.width) + 'x' + std::to_string(texture.height));
	}
	void glTexStorage2D(GLenum, GLsizei levels, GLenum format, GLsizei width, GLsizei height)
	{
		auto& texture = boundTexture();
		texture.levels = levels;
		texture.format = format;
		texture.width = width;
		texture.height = height;
		describe(texture);
		if (width < 0 || height < 0 || card->trouble("storage") != 0)
			card->error = GL_OUT_OF_MEMORY;
	}
	void glTexImage2D(GLenum, GLint level, GLint format, GLsizei width, GLsizei height, GLint, GLenum, GLenum, const void*)
	{
		auto& texture = boundTexture();
		if (level == 0)
		{
			texture.levels = std::bit_width(static_cast<unsigned int>(std::max(width, height)));
			texture.levels = texture.parameters[GL_TEXTURE_MIN_FILTER] == GL_LINEAR_MIPMAP_LINEAR ? texture.levels : 1;
			texture.format = format;
			texture.width = width;
			texture.height = height;
			describe(texture);
			if (width < 0 || height < 0 || card->trouble("storage") != 0)
				card->error = GL_OUT_OF_MEMORY;
		}
		else if (width != std::max(1, texture.width >> level) || height != std::max(1, texture.height >> level))
			card->bad("level");
	}
	void glTexSubImage2D(GLenum, GLint, GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum, const void* data)
	{
		auto& texture = boundTexture();
		const size_t size = static_cast<size_t>(width) * height * (format == GL_RED ? 1 : 4);
		const GLuint buffer = card->bound[GL_PIXEL_UNPACK_BUFFER];
		if (buffer != 0)
			data = card->buffers[buffer].data() + reinterpret_cast<uintptr_t>(data);
		texture.content = Card::mix(texture.content, std::to_string(x) + ',' + std::to_string(y) + ',' + std::to_string(width) + ',' + std::to_string(height));
		if (data != nullptr)
			texture.content = Card::mix(texture.content, data, size);
	}
	void glGenerateMipmap(GLenum) { boundTexture().content = Card::mix(boundTexture().content, "levels"); }

	void glGenFramebuffers(GLsizei count, GLuint* names) { giveNames(card->framebuffers, "framebuffer", count, names); }
	void glDeleteFramebuffers(GLsizei count, const GLuint* names) { takeNames(card->framebuffers, "framebuffer", count, names); }
	void glBindFramebuffer(GLenum target, GLuint framebuffer)
	{
		if (framebuffer != 0 && card->framebuffers.count(framebuffer) == 0)
			card->bad("framebuffer");
		if (target != GL_READ_FRAMEBUFFER)
			card->bound[GL_DRAW_FRAMEBUFFER] = framebuffer;
		if (target != GL_DRAW_FRAMEBUFFER)
			card->bound[GL_READ_FRAMEBUFFER] = framebuffer;
	}
	void glFramebufferTexture2D(GLenum target, GLenum, GLenum, GLuint texture, GLint) { card->framebuffers[card->bound[target]] = texture; }
	GLenum glCheckFramebufferStatus(GLenum) { return card->trouble("framebuffer") != 0 ? GL_FRAMEBUFFER_UNSUPPORTED : GL_FRAMEBUFFER_COMPLETE; }
	void glInvalidateFramebuffer(GLenum target, GLsizei count, const GLenum* parts)
	{
		if (card->missing.empty())
			card->event("forget " + card->target(target == GL_FRAMEBUFFER ? GL_DRAW_FRAMEBUFFER : target) + ' ' + std::to_string(Card::mix(1, parts, count * sizeof(GLenum))));
	}
	void glBlitFramebuffer(GLint a, GLint b, GLint c, GLint d, GLint e, GLint f, GLint g, GLint h, GLbitfield what, GLenum filter)
	{
		std::ostringstream out;
		out << "copy " << a << ',' << b << ',' << c << ',' << d << " to " << e << ',' << f << ',' << g << ',' << h << ' ' << what << ' ' << filter << " from " << card->target(GL_READ_FRAMEBUFFER) << card->state();
		card->event(out.str());
		card->pixels(GL_DRAW_FRAMEBUFFER) = Card::mix(card->pixels(GL_READ_FRAMEBUFFER), out.str());
	}
	void glReadPixels(GLint, GLint, GLsizei width, GLsizei height, GLenum, GLenum, void* data)
	{
		for (int i = 0; i < width * height * 4; ++i)
			static_cast<unsigned char*>(data)[i] = static_cast<unsigned char>((card->window >> (i % 7)) + static_cast<unsigned int>(i) * 31);
	}

	GLuint glCreateShader(GLenum type)
	{
		const GLuint shader = card->name("shader");
		card->shaders[shader] = { type, "" };
		return shader;
	}
	void glShaderSource(GLuint shader, GLsizei, const GLchar* const* code, const GLint* length) { card->shaders[shader].code = std::string(length != nullptr ? std::string(*code, *length).c_str() : *code); }
	void glCompileShader(GLuint shader)
	{
		auto& it = card->shaders[shader];
		const std::string part = it.type == GL_VERTEX_SHADER ? "VERTEX" : "FRAGMENT";
		const bool isOld = it.code.find("#version 100") != std::string::npos;
		it.isCompiled = it.code.find("BROKEN_" + part) == std::string::npos && (isOld || it.code.find("OLD_" + part) == std::string::npos);
	}
	static std::string shaderLog(const std::string& code)
	{
		for (const char* const word : { "SILENT", "warning", "WARNING", "note" })
		{
			if (code.find(word) != std::string::npos)
				return word == std::string("SILENT") ? "" : std::string("line 1: a ") + word;
		}
		return code.find("BROKEN") != std::string::npos ? "it is broken" : "";
	}
	void glGetShaderiv(GLuint shader, GLenum name, GLint* value)
	{
		const auto& it = card->shaders[shader];
		const std::string log = shaderLog(it.code);
		*value = name == GL_COMPILE_STATUS ? it.isCompiled : (log.empty() ? 0 : static_cast<GLint>(log.size() + 1));
	}
	void glGetShaderInfoLog(GLuint shader, GLsizei size, GLsizei* length, GLchar* out) { giveText(shaderLog(card->shaders[shader].code), size, length, out); }
	void glDeleteShader(GLuint shader)
	{
		if (card->shaders.erase(shader) == 0)
			card->bad("shader deleted twice");
	}
	GLuint glCreateProgram()
	{
		const GLuint program = card->name("program");
		card->programs[program];
		return program;
	}
	void glAttachShader(GLuint program, GLuint shader)
	{
		// The blanks that start the lines do not matter
		std::string code;
		for (const char letter : card->shaders[shader].code)
		{
			if ((letter != ' ' && letter != '\t' && letter != '\n') || (!code.empty() && code.back() != '\n'))
				code += letter;
		}
		card->programs[program].code.push_back(code);
	}
	void glLinkProgram(GLuint program)
	{
		auto& it = card->programs[program];
		it.isLinked = true;
		for (const std::string& code : it.code)
		{
			it.isLinked = it.isLinked && code.find("UNLINKED") == std::string::npos;
			Card::readNames(code, it);
		}
	}
	void glGetProgramiv(GLuint program, GLenum name, GLint* value)
	{
		const auto& it = card->programs[program];
		if (name == GL_LINK_STATUS)
			*value = it.isLinked;
		else if (name == GL_ACTIVE_UNIFORMS)
			*value = static_cast<GLint>(it.uniforms.size());
		else
		{
			const std::string log = it.code.empty() ? "" : shaderLog(it.code[0]);
			*value = log.empty() ? 1 : static_cast<GLint>(log.size() + 1);
		}
	}
	void glGetProgramInfoLog(GLuint program, GLsizei size, GLsizei* length, GLchar* out) { giveText(shaderLog(card->programs[program].code[0]), size, length, out); }
	void glDeleteProgram(GLuint program)
	{
		if (card->programs.erase(program) == 0)
			card->bad("program deleted twice");
	}
	void glUseProgram(GLuint program) { card->bound[GL_CURRENT_PROGRAM] = program; }

	GLint glGetAttribLocation(GLuint program, const GLchar* name)
	{
		const auto& names = card->programs[program].attributes;
		const auto it = std::find(names.begin(), names.end(), name);
		return it == names.end() ? -1 : static_cast<GLint>(it - names.begin());
	}
	GLint glGetUniformLocation(GLuint program, const GLchar* name)
	{
		const auto& names = card->programs[program].uniforms;
		const auto it = std::find_if(names.begin(), names.end(), [&](const auto& known)
		    { return known.first == name; });
		return it == names.end() ? -1 : static_cast<GLint>(it - names.begin());
	}
	void glGetActiveUniform(GLuint program, GLuint index, GLsizei size, GLsizei* length, GLint* count, GLenum* type, GLchar* name)
	{
		const auto& uniform = card->programs[program].uniforms[index];
		*count = 1;
		*type = uniform.second;
		giveText(uniform.first, size, length, name);
	}
	void glUniform1i(GLint place, GLint value)
	{
		const float number = static_cast<float>(value);
		card->set(place, "integer", &number, 1);
	}
	void glUniform1f(GLint place, GLfloat value) { card->set(place, "float", &value, 1); }
	void glUniform2f(GLint place, GLfloat a, GLfloat b)
	{
		const float numbers[] = { a, b };
		card->set(place, "two", numbers, 2);
	}
	void glUniform4f(GLint place, GLfloat a, GLfloat b, GLfloat c, GLfloat d)
	{
		const float numbers[] = { a, b, c, d };
		card->set(place, "four", numbers, 4);
	}
	void glUniformMatrix4fv(GLint place, GLsizei, GLboolean, const GLfloat* numbers) { card->set(place, "matrix", numbers, 16); }

	void glGenVertexArrays(GLsizei count, GLuint* names) { giveNames(card->arrays, "array", count, names); }
	void glDeleteVertexArrays(GLsizei count, const GLuint* names) { takeNames(card->arrays, "array", count, names); }
	void glBindVertexArray(GLuint array)
	{
		if (array != 0 && card->arrays.count(array) == 0)
			card->bad("array");
		card->bound[GL_VERTEX_ARRAY] = array;
	}
	void glVertexAttribPointer(GLuint index, GLint count, GLenum type, GLboolean isPart, GLsizei step, const void* offset)
	{
		if (isPart != (type == GL_UNSIGNED_BYTE))
			card->bad("color");
		auto& attribute = card->arrays[card->bound[GL_VERTEX_ARRAY]].attributes[index];
		attribute = { attribute.isEnabled, card->bound[GL_ARRAY_BUFFER], count, type, step, reinterpret_cast<uintptr_t>(offset) };
	}
	void glEnableVertexAttribArray(GLuint index) { card->arrays[card->bound[GL_VERTEX_ARRAY]].attributes[index].isEnabled = true; }

	void glDrawArrays(GLenum mode, GLint first, GLsizei count)
	{
		std::vector<size_t> corners(count);
		for (GLsizei i = 0; i < count; ++i)
			corners[i] = static_cast<size_t>(first) + i;
		card->draw(mode, corners);
	}
	void glDrawElements(GLenum mode, GLsizei count, GLenum, const void* offset)
	{
		const auto& buffer = card->buffers[card->arrays[card->bound[GL_VERTEX_ARRAY]].indices];
		const size_t start = reinterpret_cast<uintptr_t>(offset);
		if (start + count * sizeof(GLushort) > buffer.size())
			return card->bad("indices");
		std::vector<size_t> corners(count);
		for (GLsizei i = 0; i < count; ++i)
		{
			GLushort index;
			memcpy(&index, buffer.data() + start + i * sizeof(index), sizeof(index));
			corners[i] = index;
		}
		card->draw(mode, corners);
	}
}

inline const void* findCardFunction(const char* name)
{
#define CARD_ENTRY(function) { #function, reinterpret_cast<const void*>(&function) },
	static const std::map<std::string, const void*> FUNCTIONS = { CARD_FUNCTIONS(CARD_ENTRY) };
#undef CARD_ENTRY
	const auto it = FUNCTIONS.find(name);
	return it == FUNCTIONS.end() || card->missing.count(name) != 0 ? nullptr : it->second;
}
