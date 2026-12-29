// Compares the frames in Rust with the C++ code they replaced (reference/): which ones are drawn, and the part of the
// screen where they are, on two fake cards (gl_card.h). Built with -DES_TESTS=ON, run with ctest.

#include "gl_world.h"
#include "reference/OldFrames.h"

#include <functional>

namespace
{
	using namespace GlWorld;

	const float* floats(const Transform4x4f& matrix) { return matrix.numbers; }

	// Gives what is drawn to the old drawing
	class OldCard : public OldFrames::Card
	{
	  public:
		void bindTexture(uint32_t texture) override { old->bindTexture(texture); }
		void drawLines(EsVertices vertices, EsGlBlend blend) override { old->drawLines(corners(vertices), count(vertices), factor(blend.source), factor(blend.destination)); }
		void drawStrip(EsVertices vertices, EsGlBlend blend, bool hasChanged) override { old->drawTriangleStrips(corners(vertices), count(vertices), factor(blend.source), factor(blend.destination), hasChanged); }
		void drawFan(EsVertices vertices, EsGlBlend blend) override { old->drawTriangleFan(corners(vertices), count(vertices), factor(blend.source), factor(blend.destination)); }
		void drawRectangle(const float place[4], const uint32_t colors[2], float border, float radius) override
		{
			old->drawSolidRectangle(place[0], place[1], place[2], place[3], colors[0], colors[1], border, radius);
		}
		void setProjection(const float matrix[16]) override { old->setProjection(transform(matrix)); }
		void setMatrix(const float matrix[16]) override { old->setMatrix(transform(matrix)); }
		void setViewport(EsRect place) override { old->setViewport(Rect(place.x, place.y, place.width, place.height)); }
		void setScissor(EsRect place) override { old->setScissor(Rect(place.x, place.y, place.width, place.height)); }
		void setStencil(EsVertices vertices) override { old->setStencil(corners(vertices), count(vertices)); }
		void disableStencil() override { old->disableStencil(); }
		uint32_t applyEffect() override
		{
			old->postProcessShader(":/missing.glsl", 0, 0, 100, 100, {});
			return 0;
		}

	  private:
		static const Vertex* corners(EsVertices vertices) { return reinterpret_cast<const Vertex*>(vertices.items); }
		static unsigned int count(EsVertices vertices) { return static_cast<unsigned int>(vertices.count); }
		static Renderer::Blend::Factor factor(uint32_t factor) { return static_cast<Renderer::Blend::Factor>(factor); }
		static Transform4x4f transform(const float matrix[16])
		{
			Transform4x4f result;
			memcpy(result.numbers, matrix, sizeof(result.numbers));
			return result;
		}
	};

	EsScreen screen = {};
	bool isInvalid = true;   // what the old code knew of the textures
	int depth = 0;           // of the parts of the screen

	float number(int most)
	{
		return static_cast<float>(below(most * 4)) / 4.0f - (once(4) ? static_cast<float>(most) / 4.0f : 0.0f);
	}

	EsRect rect()
	{
		return { below(2200) - 200, below(1300) - 200, once(4) ? 0 : below(2000), once(4) ? 0 : below(1200) };
	}

	void changeScreen()
	{
		const auto size = []
		{ return once(100) ? 0 : 1 + below(2000); };
		screen = { size(), size(), size(), size(), once(2) ? 0 : below(100), once(2) ? 0 : below(100), once(2) ? 0 : below(50), once(2) ? 0 : below(50), once(2) ? 0 : below(5) };
		if (screen.width == 0 || screen.height == 0)
			screen.margin_x = 0;   // the places would not be numbers
		OldFrames::setScreen(screen);
		Es::screen = { screen.window_height, screen.width, screen.height, screen.turns, Es::screen.frame };
		run("place of the screen", OldFrames::updateProjection, []
		    { es_gl_fit(now, &screen); });
	}

	void changeMargins()
	{
		if (screen.width == 0 || screen.height == 0)
			return;
		screen.margin_x = below(50);
		screen.margin_y = below(50);
		OldFrames::setScreen(screen);
		run("margins", OldFrames::updateMargins, []
		    { es_gl_fit_margins(now, &screen); });
	}

	void popClip()
	{
		both("back to the part before", OldFrames::popClip, []
		    { return es_gl_pop_clip(now, &screen); });
		depth = std::max(0, depth - 1);
	}

	using Step = std::function<void()>;

	std::vector<EsVertex> corners(bool canBeEmpty)
	{
		std::vector<EsVertex> vertices(canBeEmpty && once(10) ? 0 : 1 + below(6));
		for (EsVertex& vertex : vertices)
			vertex = { { number(1900), number(1000), number(1), number(1) }, static_cast<uint32_t>(generator()), once(4) ? 0.5f : 1.0f, once(4) ? 3.0f : 0.0f, nullptr };
		return vertices;
	}

	Step vertices()
	{
		const EsGlBlend blend = { static_cast<uint32_t>(below(10)), static_cast<uint32_t>(below(10)) };
		const int kind = below(4);
		const auto items = corners(kind > 1);   // the old code read the first corner of the others
		// It moves by itself, so its frame is always drawn
		static Renderer::ShaderInfo shader = { ":/missing.glsl", {} };
		const bool hasShader = kind > 1 && !items.empty() && once(10);
		return [=]
		{
			std::vector<EsVertex> copy = items;
			const EsVertices list = { copy.data(), copy.size() };
			const EsGlShader custom = { view(shader.path), { nullptr, 0 } };
			if (hasShader)
				copy[0].shader = &shader;
			if (kind == 0)
				run(
				    "lines", [&]
				    { OldFrames::drawLines(list, blend); },
				    [&]
				    { es_gl_draw_lines(now, list, blend); });
			else if (kind == 1)
				run(
				    "fan", [&]
				    { OldFrames::drawFan(list, blend); },
				    [&]
				    { es_gl_draw_fan(now, list, blend); });
			else
				run(
				    "strip", [&]
				    { OldFrames::drawStrip(list, blend, true); },
				    [&]
				    { es_gl_draw_strip(now, list, blend, true, hasShader ? &custom : nullptr); });
		};
	}

	Step rectangle()
	{
		const std::vector<float> place = { number(1900), number(1000), number(900), number(900) };
		const std::vector<uint32_t> colors = { static_cast<uint32_t>(generator()), static_cast<uint32_t>(generator()) };
		const EsGlBlend blend = { static_cast<uint32_t>(below(10)), static_cast<uint32_t>(below(10)) };
		const float radius = once(3) ? 0.0f : number(100);
		const int kind = below(4);
		const bool fromTop = once(2);
		return [=]
		{
			if (kind == 0)
				run(
				    "rectangle", [&]
				    { OldFrames::drawRectangle(place.data(), colors.data(), 2.0f, radius); },
				    [&]
				    { es_gl_draw_rectangle(now, place.data(), colors.data(), 2.0f, radius); });
			else if (kind == 1)
				run(
				    "round rectangle", [&]
				    { OldFrames::drawRoundRect(place.data(), radius, colors[0], blend); },
				    [&]
				    { es_gl_draw_round(now, place.data(), radius, colors[0], blend); });
			else if (kind == 2)
				run(
				    "stencil", [&]
				    { OldFrames::enableRoundCornerStencil(place.data(), radius); },
				    [&]
				    { es_gl_cut_round(now, place.data(), radius); });
			else
				run(
				    "plain rectangle", [&]
				    { OldFrames::drawRect(place.data(), colors.data(), fromTop, blend); },
				    [&]
				    { es_gl_draw_plain(now, place.data(), colors.data(), fromTop, blend); });
		};
	}

	Step part()
	{
		const EsRect part = rect();
		return [=]
		{
			run(
			    "part of the screen", [&]
			    { OldFrames::pushClip(part); },
			    [&]
			    { es_gl_push_clip(now, part, &screen); });
			++depth;
		};
	}

	Step isShown()
	{
		const EsRect part = rect();
		const float decimals = static_cast<float>(below(4)) / 4.0f;
		return [=]
		{
			// Often at the end of the screen
			const auto x = static_cast<float>(part.x % 3 == 0 ? screen.width : part.x);
			const float place[4] = { x + decimals, static_cast<float>(part.y) + decimals, static_cast<float>(part.width) - decimals, static_cast<float>(part.height) - decimals };
			both(
			    "whether it can be drawn", [&]
			    { return OldFrames::isVisible(place); },
			    [&]
			    { return es_gl_shows(now, place, &screen); });
		};
	}

	Step matrix()
	{
		Transform4x4f matrix = Transform4x4f::Identity();
		matrix.numbers[once(2) ? 12 : 0] = number(900);
		return [=]
		{
			run(
			    "matrix", [&]
			    { OldFrames::setMatrix(floats(matrix)); },
			    [&]
			    { es_gl_set_matrix(now, floats(matrix)); });
		};
	}

	Step step()
	{
		const int kind = below(40);
		if (kind < 10)
			return vertices();
		if (kind < 20)
			return rectangle();
		if (kind < 25)
			return part();
		if (kind < 29)
			return popClip;
		if (kind < 33)
			return isShown();
		if (kind < 36)
			return matrix();
		if (kind < 38)
		{
			const auto texture = static_cast<uint32_t>(below(4));
			return [=]
			{
				run(
				    "bind", [&]
				    { OldFrames::bindTexture(texture); },
				    [&]
				    { es_gl_texture_bind(now, texture); });
			};
		}
		if (kind < 39 || !once(3))
			return []
			{
				run("no stencil", OldFrames::disableStencil, []
				    { es_gl_disable_stencil(now); });
			};
		return []
		{
			const float place[4] = { 0, 0, 100, 100 };
			both("effect", OldFrames::applyEffect, [&]
			    { return es_gl_apply_effect(now, view(":/missing.glsl"), place, { nullptr, 0 }, false); });
		};
	}

	std::vector<Step> frame;

	void changeFrame()
	{
		if (frame.empty() || once(4))
		{
			frame.clear();
			for (int count = below(15); count > 0; --count)
				frame.push_back(step());
		}
		else if (once(2))
			any(frame) = step();
	}

	void draw()
	{
		for (const Step& step : frame)
			step();
		while (depth > 0)
			popClip();
	}

	// They change what is seen, but nothing of the frame tells it
	void changeTexture()
	{
		const std::vector<unsigned char> pixels(4 * 4 * 4, static_cast<unsigned char>(generator()));
		void* const data = const_cast<unsigned char*>(pixels.data());
		const uint32_t place[4] = { 0, 0, 4, 4 };
		const uint32_t name = 1 + below(3);
		isInvalid = true;
		switch (below(4))
		{
		case 0:
			both(
			    "create a texture", [&]
			    { return old->createTexture(Renderer::Texture::RGBA, true, false, 4, 4, data); },
			    [&]
			    { return es_gl_texture_create(now, { EsGlTextureKind::Color, true, false, false, { 4, 4 } }, data); });
			break;
		case 1:
			run(
			    "destroy a texture", [&]
			    { old->destroyTexture(name); },
			    [&]
			    { es_gl_texture_destroy(now, name); });
			break;
		default:
			run(
			    "update a texture", [&]
			    { old->updateTexture(name, Renderer::Texture::RGBA, 0, 0, 4, 4, data); },
			    [&]
			    { es_gl_texture_update(now, name, EsGlTextureKind::Color, place, data); });
		}
	}

	bool takeChange(bool hasChanged)
	{
		return std::exchange(isInvalid, false) || hasChanged;
	}

	int drawn = 0, skipped = 0;

	void show()
	{
		++Es::screen.frame;
		run(
		    "frame", []
		    { old->swapBuffers(); },
		    []
		    {
			es_gl_end_frame(now);
			es_gl_start_frame(now, false); });
		// Or it is not a frame of the main loop, as the splash screen
		if (!once(20))
		{
			OldFrames::show(Es::screen.frame);
			es_gl_probe_shown(now, Es::screen.frame);
		}
	}

	void goThroughFrame()
	{
		if (once(3))
			changeFrame();
		if (once(20))
			changeScreen();
		if (once(20))
			changeMargins();
		if (once(10))
			changeTexture();

		const bool hasChanged = once(15), isLate = once(30);
		const bool isUseful = both(
		    "start of the frame", [&]
		    { return OldFrames::begin(takeChange(hasChanged), Es::screen.frame); },
		    [&]
		    { return es_gl_probe_begin(now, hasChanged, Es::screen.frame); });
		check(isUseful == OldFrames::isProbing() && isUseful == es_gl_is_probing(now), "whether the frame is gone through");
		bool isDrawn = true;
		if (isUseful)
		{
			draw();
			if (once(20))
				changeTexture();
			check(newCard.events.empty(), "nothing goes to the card");
			isDrawn = both(
			    "end of the frame", [&]
			    { return OldFrames::end(takeChange(isLate)); },
			    [&]
			    { return es_gl_probe_end(now, isLate); });
		}
		++(isDrawn ? drawn : skipped);
		if (isDrawn)
		{
			draw();
			show();
		}
	}
}   // namespace

int main()
{
	Es::folder = fs::temp_directory_path() / "es-rust-frames-tests";
	oldCard = {};
	oldCard.major = 4;
	oldCard.minor = 6;
	newCard = oldCard;

	GL3Renderer renderer;
	old = &renderer;
	OldCard oldDrawing;
	OldFrames::card = &oldDrawing;
	run(
	    "start", []
	    { old->createContext(); },
	    []
	    { es_gl_open(now, &FUNCTIONS, findCardFunction, false); });
	changeScreen();
	for (int i = 0; i < 40000; ++i)
		goThroughFrame();

	check(drawn > 5000 && skipped > 5000, "enough frames that are drawn, and that are not");
	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	printf("%d frames, %d that the screen already showed\n", drawn, skipped);
	return failures == 0 ? 0 : 1;
}
