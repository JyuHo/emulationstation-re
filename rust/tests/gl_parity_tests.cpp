// Compares the drawing in Rust with the C++ code it replaced (reference/): the same things are drawn on two fake cards
// (gl_card.h), that tell what each drawing would show. Built with -DES_TESTS=ON, run with ctest.

#include "gl_world.h"

namespace
{
	using namespace GlWorld;

	const char* const SHADERS[] = { ":/shaders/plain.glsl", ":/shaders/retro.glsl", ":/shaders/version.glsl", ":/shaders/old.glsl", ":/shaders/oldfragment.glsl", ":/shaders/broken.glsl", ":/shaders/half.glsl", ":/shaders/brokenversion.glsl", ":/shaders/unlinked.glsl", ":/shaders/warning.glsl", ":/shaders/blur.glsl", ":/missing.glsl" };
	const char* const PRESETS[] = { ":/shaders/two.glslp", ":/shaders/three.GLSLP", ":/shaders/four.glslp", ":/shaders/one.glslp", ":/shaders/empty.glslp" };

	void write(const std::string& name, const std::string& content)
	{
		std::ofstream(Es::folder / "shaders" / name, std::ios::binary) << content;
	}

	void writeShaders()
	{
		const std::string es = "COMPAT_ATTRIBUTE vec2 VertexCoord;\nCOMPAT_ATTRIBUTE vec2 TexCoord;\nCOMPAT_ATTRIBUTE vec4 COLOR;\nuniform mat4 MVPMatrix;\nuniform sampler2D u_tex;\n";
		const std::string theme = "uniform vec4 tint;\nuniform vec2 place;\nuniform float strength;\nuniform int count;\nuniform bool isOn;\nuniform vec3 unknown;\n";
		write("plain.glsl", es + theme + "uniform vec2 textureSize;\nuniform vec2 outputSize;\nuniform vec2 outputOffset;\nuniform float saturation;\nuniform float es_cornerRadius;\n");
		write("retro.glsl", "attribute vec2 positionVertex;\nattribute vec2 texCoordVertex;\nattribute vec4 colorVertex;\nuniform mat4 MVPMatrix;\nuniform vec2 TextureSize;\nuniform vec2 InputSize;\nuniform vec2 OutputSize;\nuniform int FrameCount;\nuniform int FrameDirection;\nuniform sampler2D Texture;\n" + theme);
		write("version.glsl", "#version 330 core\n" + es + "uniform vec2 resolution;\nuniform float tint;\n// note\n");
		write("old.glsl", es + "// OLD_VERTEX\n");
		write("oldfragment.glsl", es + "// OLD_FRAGMENT\nuniform vec2 Resolution;\n");
		write("broken.glsl", es + "// BROKEN_VERTEX\n");
		write("half.glsl", es + "// BROKEN_FRAGMENT SILENT\n");
		write("brokenversion.glsl", "#version 100\n" + es + "// BROKEN_FRAGMENT\n");
		write("unlinked.glsl", es + "// UNLINKED warning\n");
		write("warning.glsl", es + "// WARNING\nuniform float strength;\n");
		write("blur.glsl", es + "uniform float blur;\nuniform vec2 textureSize;\n");
		write("one.glslp", "shaders = 1\nshader0 = plain.glsl\nparameters = \"strength;tint\"\nstrength = 0.5\ntint = ff8000\n");
		write("two.glslp", "shaders = 2\nshader0 = plain.glsl\nshader1 = \"retro.glsl\"\nparameters = \"count\"\ncount = 4\n");
		write("three.GLSLP", "shaders = 4\nshader0 = version.glsl\nshader1 = broken.glsl\nshader2 = ./blur.glsl\nshader3 = :/shaders/plain.glsl\n");
		write("four.glslp", "shaders = 4\nshader0 = plain.glsl\nshader1 = plain.glsl\nshader2 = retro.glsl\nshader3 = warning.glsl\nparameters = \"place;strength\"\nplace = \"1 2\"\n");
		write("empty.glslp", "shaders = 1\nshader0 = missing.glsl\n");
	}

	std::string value()
	{
		static const char* const PARTS[] = { "0", "1", "12", "255", " ", " ", ".", ".5", "-", "+", "ff", "ff8000", "x", "1.5 ", "true", "yes" };
		std::string result;
		for (int i = below(5); i > 0; --i)
			result += any(PARTS);
		return result;
	}

	std::map<std::string, std::string> parameters()
	{
		static const char* const NAMES[] = { "tint", "place", "strength", "count", "isOn", "unknown", "blur", "saturation", "nothing" };
		static std::map<std::string, std::string> last;
		// Often the same ones as the last time: they are not given twice
		if (once(3))
		{
			last.clear();
			for (int i = below(6); i > 0; --i)
				last[any(NAMES)] = value();
		}
		if (once(4))
			last["blur"] = std::to_string(below(40));
		return last;
	}

	std::vector<EsGlParameter> toRust(const std::map<std::string, std::string>& parameters)
	{
		std::vector<EsGlParameter> list;
		for (const auto& [name, value] : parameters)
			list.push_back({ view(name), view(value) });
		return list;
	}

	float number(int most)
	{
		return static_cast<float>(below(most * 8)) / (once(3) ? 7.0f : 8.0f) - (once(4) ? static_cast<float>(most) / 4.0f : 0.0f);
	}

	Renderer::Blend::Factor factor()
	{
		using namespace Renderer::Blend;
		return once(4) ? static_cast<Factor>(below(10)) : (once(2) ? SRC_ALPHA : ONE_MINUS_SRC_ALPHA);
	}

	struct Drawing
	{
		std::vector<Vertex> vertices;
		Renderer::ShaderInfo shader;

		void give(const std::function<void(EsVertices, const EsGlShader*)>& draw)
		{
			const Renderer::ShaderInfo* custom = vertices.empty() ? nullptr : vertices[0].customShader;
			const auto list = custom == nullptr ? std::vector<EsGlParameter>() : toRust(custom->parameters);
			const EsGlShader rust = { view(shader.path), { list.data(), list.size() } };
			draw(Renderer::toRust(vertices.data(), vertices.size()), custom == nullptr || custom->path.empty() ? nullptr : &rust);
		}
	};
	Drawing strip;   // the last one, that can be drawn again

	Vertex corner()
	{
		return { { number(1920), number(1080) }, { static_cast<float>(below(3)) / 2.0f, static_cast<float>(below(3)) / 2.0f }, static_cast<unsigned int>(generator()) };
	}

	std::vector<Vertex> corners(size_t count)
	{
		std::vector<Vertex> list(count);
		for (Vertex& vertex : list)
			vertex = corner();
		return list;
	}

	void makeStrip()
	{
		const int kind = below(40);
		if (kind < 20)
			strip.vertices = corners(4);
		else if (kind < 36)
		{
			strip.vertices = corners(6 * (kind == 35 ? 900 + below(2000) : 1 + below(40)));
			for (size_t i = 0; i < strip.vertices.size(); i += 6)
			{
				strip.vertices[i].pos = strip.vertices[i + 1].pos;
				strip.vertices[i + 5].pos = strip.vertices[i + 4].pos;
			}
			if (once(6))
				strip.vertices[below(static_cast<int>(strip.vertices.size()))].pos = { -1, -1 };
		}
		else
			strip.vertices = corners(kind == 39 && once(8) ? 65530 + below(12) : below(12));

		if (strip.vertices.empty())
			return;
		Vertex& first = strip.vertices[0];
		first.saturation = once(4) ? 0.5f : 1.0f;
		first.cornerRadius = once(5) ? number(20) : 0.0f;
		if (once(4))
		{
			strip.shader.path = once(8) ? "" : any(SHADERS);
			strip.shader.parameters = parameters();
			first.customShader = &strip.shader;
		}
	}

	std::vector<unsigned int> textures;   // that exist, or that did

	unsigned int texture()
	{
		if (textures.empty() || once(8))
			return once(3) ? 777 : 0;
		return any(textures);
	}

	std::vector<unsigned char> bytes(size_t count)
	{
		std::vector<unsigned char> list(count);
		for (unsigned char& byte : list)
			byte = static_cast<unsigned char>(generator());
		return list;
	}

	void createTexture()
	{
		const bool isLarge = once(12);
		const auto side = [&]
		{ return static_cast<unsigned int>(once(20) ? 0 : (isLarge ? 256 + below(40) : 1 + below(40))); };
		const auto kind = once(3) ? Renderer::Texture::ALPHA : Renderer::Texture::RGBA;
		const bool isSmooth = once(2), isRepeated = once(3), hasLevels = once(4);
		const unsigned int width = side(), height = side();
		auto pixels = bytes(static_cast<size_t>(width) * height * 4);
		unsigned char* data = once(3) ? nullptr : pixels.data();
		const EsGlTexture rust = { static_cast<EsGlTextureKind>(kind), isSmooth, isRepeated, hasLevels, { width, height } };
		textures.push_back(both(
		    "create a texture", [&]
		    { return hasLevels ? old->createMipmappedTexture(kind, isSmooth, isRepeated, width, height, data) : old->createTexture(kind, isSmooth, isRepeated, width, height, data); },
		    [&]
		    { return es_gl_texture_create(now, rust, data); }));
	}

	void updateTexture()
	{
		const unsigned int name = texture();
		// Often the whole texture, as the videos do
		const auto it = oldCard.textures.find(name);
		const auto known = it == oldCard.textures.end() ? Card::Texture() : it->second;
		const bool isWhole = !once(4) && known.width > 0;
		const auto kind = (known.format == GL_R8) != once(20) ? Renderer::Texture::ALPHA : Renderer::Texture::RGBA;
		uint32_t place[4] = { 0, 0, static_cast<uint32_t>(known.width), static_cast<uint32_t>(known.height) };
		if (!isWhole)
		{
			for (uint32_t& value : place)
				value = static_cast<uint32_t>(once(30) ? -1 : below(20));
		}
		if (place[2] > 5000 || place[3] > 5000)
			place[2] = place[3] = 1;
		auto pixels = bytes(static_cast<size_t>(place[2]) * place[3] * 4);
		unsigned char* data = once(9) ? nullptr : pixels.data();
		run(
		    "update a texture", [&]
		    { old->updateTexture(name, kind, place[0], place[1], place[2], place[3], data); },
		    [&]
		    { es_gl_texture_update(now, name, static_cast<EsGlTextureKind>(kind), place, data); });
	}

	void drawStrip()
	{
		const bool isAgain = !strip.vertices.empty() && once(5);
		if (!isAgain)
			makeStrip();
		const auto source = factor(), destination = factor();
		// The empty strips stop before the first corner is read
		run(
		    "strip", [&]
		    { old->drawTriangleStrips(strip.vertices.data(), strip.vertices.size(), source, destination, !isAgain); },
		    [&]
		    { strip.give([&](EsVertices vertices, const EsGlShader* shader)
			      { es_gl_draw_strip(now, vertices, { source, destination }, !isAgain, shader); }); });
	}

	void drawOthers()
	{
		auto vertices = corners(1 + below(30));
		vertices[0].saturation = once(3) ? 0.25f : 1.0f;
		const EsVertices list = Renderer::toRust(vertices.data(), vertices.size());
		const auto source = factor(), destination = factor();
		const auto count = static_cast<unsigned int>(vertices.size());
		const float place[4] = { number(1000), number(1000), number(500), number(500) };
		const float radius = once(2) ? 0.0f : number(30);
		switch (below(5))
		{
		case 0:
			run(
			    "lines", [&]
			    { old->drawLines(vertices.data(), count, source, destination); },
			    [&]
			    { es_gl_draw_lines(now, list, { source, destination }); });
			break;
		case 1:
			run(
			    "fan", [&]
			    { old->drawTriangleFan(vertices.data(), count, source, destination); },
			    [&]
			    { es_gl_draw_fan(now, list, { source, destination }); });
			break;
		case 2:
			run(
			    "stencil", [&]
			    {
				const auto shape = Renderer::createRoundRect(place[0], place[1], place[2], place[3], radius, 0xFFFFFFFF);
				old->setStencil(shape.data(), static_cast<unsigned int>(shape.size())); },
			    [&]
			    { es_gl_cut_round(now, place, radius); });
			break;
		case 3:
			run(
			    "no stencil", [&]
			    { old->disableStencil(); },
			    [&]
			    { es_gl_disable_stencil(now); });
			break;
		default:
		{
			const uint32_t colors[2] = { once(4) ? 0 : static_cast<uint32_t>(generator()) << below(9), once(3) ? 0 : static_cast<uint32_t>(generator()) << below(9) };
			const float border = once(3) ? 0.0f : number(10);
			run(
			    "rectangle", [&]
			    { old->drawSolidRectangle(place[0], place[1], place[2], place[3], colors[0], colors[1], border, radius); },
			    [&]
			    { es_gl_draw_rectangle(now, place, colors, border, radius); });
		}
		}
	}

	void applyEffect()
	{
		const std::string path = once(2) ? any(SHADERS) : any(PRESETS);
		const auto map = parameters();
		const auto list = toRust(map);
		const float place[4] = { number(300), number(300), number(900) + 1, number(900) + 1 };
		// Often the same size: the pictures are then used again
		const bool isScreen = once(2);
		const float whole[4] = { 0, 0, 1280, 720 };
		const float(&area)[4] = isScreen ? whole : place;
		const bool isKept = once(4);
		const unsigned int result = both(
		    "effect " + path, [&]
		    {
			unsigned int kept = 0;
			old->postProcessShader(path, area[0], area[1], area[2], area[3], map, isKept ? &kept : nullptr);
			return kept; },
		    [&]
		    { return es_gl_apply_effect(now, view(path), area, { list.data(), list.size() }, isKept); });
		if (result != 0)
			textures.push_back(result);
	}

	bool isCut = false;   // only a part of the window is drawn

	void changePlace()
	{
		Transform4x4f matrix = Transform4x4f::Identity();
		for (const int index : { 0, 1, 4, 5 })
			matrix.numbers[index] = once(2) ? matrix.numbers[index] : number(3);
		matrix.numbers[12] = number(900);
		matrix.numbers[13] = number(900);
		static const int DEEP[] = { 2, 3, 6, 7, 8, 14, 15 };
		if (once(12))
			matrix.numbers[any(DEEP)] = number(4);

		const EsRect place = { below(4) * 100, below(4) * 100, 100 + below(3) * 50, 100 + below(3) * 50 };
		const Rect rect(place.x, place.y, place.width, place.height);
		// The other places of the screen are in frames_parity_tests.cpp
		const EsScreen whole = { place.width, Es::screen.windowHeight, place.width, place.height, 0, 0, 0, 0, 0 };
		const EsScreen part = { place.width, Es::screen.windowHeight, place.width, place.height, place.x, place.y, 0, 0, 0 };
		switch (below(8))
		{
		case 0:
		case 1:
			run(
			    "place of the screen", [&]
			    {
				Transform4x4f projection = Transform4x4f::Identity();
				const float limits[6] = { 0, static_cast<float>(rect.w), static_cast<float>(rect.h), 0, -1.0f, 1.0f };
				es_transform_project(projection.numbers, limits);
				old->setViewport(rect);
				old->setProjection(projection); },
			    [&]
			    { es_gl_fit(now, &part); });
			break;
		case 2:
		case 3:
			if (isCut)
			{
				run(
				    "whole window", []
				    { old->setScissor(Rect()); },
				    [&]
				    { es_gl_pop_clip(now, &whole); });
			}
			isCut = !isCut || once(2);
			if (isCut)
			{
				run(
				    "part of the window", [&]
				    { old->setScissor(rect); },
				    [&]
				    { es_gl_push_clip(now, place, &whole); });
			}
			break;
		default:
			run(
			    "matrix", [&]
			    { old->setMatrix(matrix); },
			    [&]
			    { es_gl_set_matrix(now, matrix.numbers); });
		}
	}

	const EsScreen NO_SCREEN = {};

	std::vector<uint64_t> oldCounters()
	{
		const auto stats = old->getRenderStats();
		return { stats.quads, stats.draws, stats.singleQuadDraws, stats.indexedDraws, stats.pboUploads, Renderer::performanceCounters.pboFallbacks, Renderer::performanceCounters.streamOrphans, Renderer::performanceCounters.batchFlushes };
	}

	std::vector<uint64_t> newCounters()
	{
		EsGlCounters c;
		es_gl_counters(now, &c);
		return { c.quads, c.draws, c.singleQuads, c.indexedBatches, c.pixelBuffers, c.directPixels, c.newMemories, c.batches };
	}

	void endFrame()
	{
		both("counters", oldCounters, newCounters);
		Renderer::transparentWindow = once(5);
		run(
		    "frame", []
		    { old->swapBuffers(); },
		    []
		    {
			es_gl_end_frame(now);
			es_gl_start_frame(now, Renderer::transparentWindow); });
		++Es::screen.frame;
		if (once(10))
		{
			run(
			    "counters to 0", []
			    { old->resetRenderStats(); },
			    []
			    { es_gl_reset_counters(now); });
		}
		if (once(10))
		{
			const int width = below(20) - 1, height = below(20) - 1;
			both(
			    "picture", [&]
			    {
				const auto pixels = old->picture(width, height);
				return std::string(pixels.begin(), pixels.end()); },
			    [&]
			    {
				std::string pixels;
				es_gl_picture(now, width, height, &pixels, append);
				return pixels; });
		}
	}

	void doSomething()
	{
		const int kind = below(100);
		if (kind < 40)
			drawStrip();
		else if (kind < 52)
			drawOthers();
		else if (kind < 66)
			changePlace();
		else if (kind < 80)
		{
			const unsigned int name = texture();
			run(
			    "bind", [&]
			    { old->bindTexture(name); },
			    [&]
			    { es_gl_texture_bind(now, name); });
		}
		else if (kind < 84)
			createTexture();
		else if (kind < 89)
			updateTexture();
		else if (kind < 90)
		{
			const unsigned int name = texture();
			run(
			    "destroy a texture", [&]
			    { old->destroyTexture(name); },
			    [&]
			    { es_gl_texture_destroy(now, name); });
		}
		else if (kind < 94)
			applyEffect();
		else if (kind < 98)
			endFrame();
		else if (kind < 99)
		{
			const std::string shader = once(4) ? "" : any(SHADERS);
			both(
			    "corners of " + shader, [&]
			    { return old->shaderSupportsCornerSize(shader); },
			    [&]
			    { return es_gl_shader_knows_corners(now, view(shader)); });
		}
		else if (once(4))
		{
			Es::screen.turns = once(3) ? below(4) : 0;
			Es::screen.width = 1280 + 640 * below(2);
			Es::screen.height = 720 + 360 * below(2);
			run(
			    "forget", []
			    { old->resetCache(); },
			    []
			    { es_gl_reset(now); });
		}
	}

	std::vector<std::pair<std::string, std::string>> information()
	{
		std::vector<std::pair<std::string, std::string>> list;
		es_gl_information(now, &list, [](void* out, EsText name, EsText value)
		    { static_cast<decltype(list)*>(out)->emplace_back(text(name), text(value)); });
		return list;
	}

	void checkContext(unsigned int seed)
	{
		oldCard = {};
		oldCard.seed = seed;
		// Some cards never have a problem
		oldCard.troubles = seed % 3 == 0 ? 0 : 20 + below(200);
		static const std::pair<int, int> VERSIONS[] = { { 4, 6 }, { 3, 3 }, { 4, 3 }, { 2, 1 } };
		std::tie(oldCard.major, oldCard.minor) = any(VERSIONS);
		newCard = oldCard;
		// They are newer than OpenGL 3.3
		if (seed % 5 == 0)
		{
			newCard.missing = { "glInvalidateFramebuffer", "glTexStorage2D" };
			oldCard.missing = { "glInvalidateFramebuffer" };
		}
		Es::screen = { 1080, 1280, 720, 0, below(1000) };
		textures.clear();
		strip = {};
		if (isCut)
			es_gl_pop_clip(now, &NO_SCREEN);
		isCut = false;

		GL3Renderer renderer;
		old = &renderer;
		run(
		    "start", []
		    {
			old->createContext();
			old->setMatrix(Transform4x4f::Identity());
			old->setProjection(Transform4x4f::Identity()); },
		    []
		    { es_gl_open(now, &FUNCTIONS, findCardFunction, false); });
		both(
		    "information", []
		    { return old->getDriverInformation(); },
		    information);
		for (int i = 0; i < 400; ++i)
			doSomething();
		both("counters", oldCounters, newCounters);
		both(
		    "end", []
		    {
			old->destroyContext();
			Renderer::sdlContext = nullptr;
			return card->left(); },
		    []
		    {
			es_gl_close(now);
			return card->left(); });
	}

	// What the C++ code did not have
	void checkWithoutContext()
	{
		card = &newCard;
		newCard = {};
		newCard.missing = { "glUseProgram", "glDrawArrays" };
		const bool isOpen = es_gl_open(now, &FUNCTIONS, findCardFunction, false);
		const std::vector<std::string> lines = takeLog();
		check(!isOpen && lines.size() == 2 && lines[0] == "0 OpenGL: the graphics driver has no glUseProgram", "a driver that is too old");

		// As the textures that are given back when the program ends
		const uint32_t colors[2] = { 1, 2 };
		const float place[4] = { 0, 0, 10, 10 };
		es_gl_texture_destroy(now, 3);
		es_gl_texture_bind(now, 3);
		es_gl_draw_rectangle(now, place, colors, 1, 0);
		es_gl_close(now);
		const EsGlTexture texture = { EsGlTextureKind::Color, false, false, false, { 1, 1 } };
		check(es_gl_texture_create(now, texture, nullptr) == 0 && newCard.events.empty(), "no context");
	}
}   // namespace

int main()
{
	Es::folder = fs::temp_directory_path() / "es-rust-gl-tests";
	fs::create_directories(Es::folder / "shaders");
	writeShaders();
	for (unsigned int seed = 0; seed < 150; ++seed)
		checkContext(seed);
	checkWithoutContext();
	fs::remove_all(Es::folder);

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	printf("%zu drawings, %zu lines of log\n", drawings, troubles);
	return failures == 0 ? 0 : 1;
}
