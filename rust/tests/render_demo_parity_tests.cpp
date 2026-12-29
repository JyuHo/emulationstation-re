// Compares the rendering demo in Rust with the C++ code it replaced: GuiRenderDemo.cpp. Built with -DES_TESTS=ON,
// run with ctest.

#include "es_rust_render_demo.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	int failures = 0;
	std::mt19937 generator(20261229);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	struct RefText
	{
		int page;
		const char* text;
		float x, y, w, h;
		int font;
		uint32_t color;
	};
	static const RefText REF_TEXTS[] = {
		{ 0, "TEXT RENDERING", 0.06f, 0.08f, 0.86f, 0.0f, 0, 0xFFFFFFFF },
		{ 0, "Single-pass outline, shadow, letter spacing and shaped Arabic.", 0.06f, 0.15f, 0.86f, 0.0f, 2, 0xA0A6B8FF },
		{ 0, "OUTLINE / GLOW", 0.08f, 0.27f, 0.86f, 0.0f, 1, 0xFFFFFFFF },
		{ 0, "OFFSET SHADOW", 0.08f, 0.39f, 0.86f, 0.0f, 1, 0xFFFFFFFF },
		{ 0, "LETTER SPACING", 0.08f, 0.51f, 0.86f, 0.0f, 4, 0xFFFFFFFF },
		{ 0, "ARABIC / HARFBUZZ SHAPING", 0.08f, 0.64f, 0.86f, 0.0f, 3, 0x8B5CF6FF },
		{ 0, "مرحبا بكم في عالم الألعاب", 0.08f, 0.69f, 0.86f, 0.0f, 1, 0xFFFFFFFF },
		{ 0, "The Arabic line is shaped by HarfBuzz, not just reordered by FriBidi.", 0.08f, 0.80f, 0.86f, 0.0f, 3, 0xA0A6B8FF },
		{ 0, "Vertical auto-scroll uses the R8 glyph atlas and must stay white, not red.", 0.08f, 0.87f, 0.55f, 0.08f, 3, 0xFFFFFFFF },
		{ 1, "SHAPES & EFFECTS", 0.06f, 0.08f, 0.86f, 0.0f, 0, 0xFFFFFFFF },
		{ 1, "Rounded rectangles with gradients and inner/outer shadows.", 0.06f, 0.15f, 0.86f, 0.0f, 2, 0xA0A6B8FF },
		{ 1, "GRADIENT + OUTER SHADOW", 0.10f, 0.31f, 0.35f, 0.0f, 2, 0xFFFFFFFF },
		{ 1, "INNER SHADOW + BORDER", 0.57f, 0.31f, 0.33f, 0.0f, 2, 0xFFFFFFFF },
		{ 1, "These effects reuse border.glsl and need no extra image assets.", 0.07f, 0.68f, 0.86f, 0.0f, 3, 0xA0A6B8FF },
		{ 2, "FROSTED GLASS", 0.06f, 0.08f, 0.86f, 0.0f, 0, 0xFFFFFFFF },
		{ 2, "The live screen behind this panel is blurred with a 5-pass Kawase filter.", 0.06f, 0.15f, 0.60f, 0.0f, 2, 0xE0E4F0FF },
		{ 2, "CONTROL CENTER STYLE", 0.16f, 0.40f, 0.48f, 0.0f, 5, 0xFFFFFFFF },
		{ 2, "Blur is computed from the current framebuffer and cached by the\non-demand renderer when the overlay is static.", 0.16f, 0.47f, 0.48f, 0.16f, 2, 0xC8CEDCFF },
		{ 3, "RENDER STATS", 0.06f, 0.08f, 0.86f, 0.0f, 0, 0xFFFFFFFF },
		{ 3, "Live counters from the GL3/GLES3 renderer.", 0.06f, 0.15f, 0.86f, 0.0f, 2, 0xA0A6B8FF },
		{ 3, "", 0.07f, 0.24f, 0.86f, 0.50f, 2, 0xE0E4F0FF },
		{ 3, "F12 saves a PNG in the screenshots directory.", 0.07f, 0.86f, 0.86f, 0.0f, 3, 0x8B5CF6FF },
		{ 0, "RENDER LAB  •  1/4", 0.04f, 0.035f, 0.86f, 0.0f, 3, 0x8B5CF6FF },
		{ 1, "RENDER LAB  •  2/4", 0.04f, 0.035f, 0.86f, 0.0f, 3, 0x8B5CF6FF },
		{ 2, "RENDER LAB  •  3/4", 0.04f, 0.035f, 0.86f, 0.0f, 3, 0x8B5CF6FF },
		{ 3, "RENDER LAB  •  4/4", 0.04f, 0.035f, 0.86f, 0.0f, 3, 0x8B5CF6FF },
	};

	void compareTexts()
	{
		std::vector<std::string> found;
		es_render_demo_texts(&found, [](void* out, const EsRenderDemoText* def)
		    {
			    auto& rows = *static_cast<std::vector<std::string>*>(out);
			    rows.push_back(std::to_string(def->page) + "|" + text(def->text) + "|" + std::to_string(def->x) + "|" + std::to_string(def->y) + "|" + std::to_string(def->width) + "|" + std::to_string(def->height) + "|" +
			        std::to_string(static_cast<int>(def->font)) + "|" + std::to_string(def->color)); });
		std::vector<std::string> expected;
		for (const auto& row : REF_TEXTS)
			expected.push_back(std::to_string(row.page) + "|" + row.text + "|" + std::to_string(row.x) + "|" + std::to_string(row.y) + "|" + std::to_string(row.w) + "|" + std::to_string(row.h) + "|" + std::to_string(row.font) + "|" + std::to_string(row.color));
		check(found == expected, "the texts of the demo");

		int glows = 0, offsets = 0, spacings = 0, scrolls = 0, stats = 0;
		es_render_demo_texts(&glows, [](void* out, const EsRenderDemoText* def)
		    {
			    auto& counts = *static_cast<int*>(out);
			    counts += def->glowSize > 0 ? 1 : 0;
			    if (def->hasGlowOffset)
				    counts += 100;
			    if (def->letterSpacing > 0)
				    counts += 10000;
			    if (def->autoScrollVertical)
				    counts += 1000000;
			    if (def->isStats)
				    counts += 100000000; });
		check(glows == 3 + 100 + 10000 + 1000000 + 100000000, "the modifiers of the texts");
	}

	void compareRects()
	{
		struct Rect
		{
			int page;
			float x, y, w, h;
			std::vector<std::string> props;
		};
		std::vector<Rect> found;
		es_render_demo_rects(&found, [](void* out, const EsRenderDemoRect* def)
		    {
			    Rect rect = { def->page, def->x, def->y, def->width, def->height, {} };
			    for (size_t i = 0; i < def->propertyCount; ++i)
			    {
				    const EsRenderDemoProperty& prop = def->properties[i];
				    std::string value;
				    switch (prop.kind)
				    {
				    case EsRenderDemoPropertyKind::Int:
					    value = "i" + std::to_string(prop.integer);
					    break;
				    case EsRenderDemoPropertyKind::Float:
					    value = "f" + std::to_string(prop.number);
					    break;
				    case EsRenderDemoPropertyKind::Text:
					    value = "s" + text(prop.text);
					    break;
				    }
				    rect.props.push_back(text(prop.name) + "=" + value);
			    }
			    static_cast<std::vector<Rect>*>(out)->push_back(rect); });
		check(found.size() == 3, "the number of rectangles");
		if (found.size() != 3)
			return;
		check(found[0].page == 1 && found[0].x == 0.07f && found[0].y == 0.26f && found[0].w == 0.41f && found[0].h == 0.34f, "the gradient rectangle");
		check(found[0].props == std::vector<std::string>{ "color=i" + std::to_string(0x5B2EFFE6u), "colorEnd=i" + std::to_string(0x00C2FFE6u), "gradientType=shorizontal", "roundCorners=f22.000000", "borderSize=f1.000000", "borderColor=i" + std::to_string(0xFFFFFF40u), "outerShadowSize=f14.000000", "outerShadowColor=i" + std::to_string(0x00000090u) }, "the properties of the gradient");
		check(found[1].page == 1 && found[1].x == 0.54f && found[1].props.size() == 8, "the inner shadow rectangle");
		check(found[2].page == 2 && found[2].props.size() == 6, "the glass rectangle");
	}

	void compareFonts()
	{
		for (int kind = 0; kind < 6; ++kind)
		{
			for (int height = 1; height < 3000; height += 37 + below(80))
			{
				const float h = static_cast<float>(height);
				int expected = 0;
				const int titleSize = static_cast<int>(std::max(28.0f, h * 0.058f));
				const int bigSize = static_cast<int>(std::max(24.0f, h * 0.070f));
				const int bodySize = static_cast<int>(std::max(16.0f, h * 0.034f));
				const int smallSize = static_cast<int>(std::max(13.0f, h * 0.024f));
				if (kind == 0)
					expected = titleSize;
				else if (kind == 1)
					expected = bigSize;
				else if (kind == 2)
					expected = bodySize;
				else if (kind == 3)
					expected = smallSize;
				else if (kind == 4)
					expected = static_cast<int>(bigSize * 0.75f);
				else
					expected = static_cast<int>(bigSize * 0.65f);
				check(es_render_demo_font_size(static_cast<EsRenderDemoFont>(kind), h) == expected, "font size");
			}
		}
	}

	void compareStats()
	{
		EsRenderDemoStats stats = {};
		stats.quads = below(1000000);
		stats.draws = below(100000);
		stats.singleQuadDraws = below(10000);
		stats.indexedDraws = below(10000);
		stats.pboUploads = below(1000);
		stats.renderOnDemand = below(2) != 0;
		stats.videoPreviews = below(2) != 0;
		stats.menuBackdropBlur = below(2) != 0;
		stats.ecoMode = below(2) != 0;
		const std::string driver = std::string("GL") + static_cast<char>('A' + below(5)) + "\xC3";
		const std::string shots = "/tmp/shot " + std::to_string(below(100));
		std::string found;
		es_render_demo_stats_text(&stats, view(driver), view(shots), &found, append);
		auto yesNo = [](bool value)
		{ return value ? "on" : "off"; };
		std::ostringstream ss;
		ss << "Draw calls: " << stats.draws << "     Quads: " << stats.quads << "     Single-quad: " << stats.singleQuadDraws << "     Indexed: " << stats.indexedDraws
		   << "\nPBO uploads: " << stats.pboUploads
		   << "\n\nRender on demand: " << yesNo(stats.renderOnDemand) << "     Video previews: " << yesNo(stats.videoPreviews)
		   << "\nBackdrop blur: " << yesNo(stats.menuBackdropBlur) << "     Eco mode: " << yesNo(stats.ecoMode)
		   << "\n\nRenderer: " << driver << "\nScreenshots: " << shots;
		check(found == ss.str(), "the statistics text");

		for (int page = -2; page < 8; ++page)
		{
			std::string name;
			es_render_demo_capture_name(page, &name, append);
			const char* pageName = page >= 0 && page < 4 ? (const char*[]){ "text", "shapes", "glass", "stats" }[page] : "unknown";
			check(name == "page-" + std::to_string(page + 1) + "-" + pageName + ".png", "the capture name");
		}
	}

	struct OldDemo
	{
		int page = 0;
		bool hasCaptureDir;
		int pageCount = 4;
		float settled = 0.0f, statsElapsed = 0.0f;
		bool capturePending = false, captured = false;

		explicit OldDemo(bool capture)
		    : hasCaptureDir(capture)
		{
		}

		struct Action
		{
			int page;
			bool statsChanged, pageChanged, quit;
		};

		int setPage(int next)
		{
			page = std::clamp(next, 0, pageCount - 1);
			settled = 0.0f;
			captured = false;
			capturePending = false;
			return page;
		}

		Action update(int deltaTime)
		{
			Action action = { page, false, false, false };
			statsElapsed += deltaTime;
			if (page == 3 && statsElapsed > 250.0f)
			{
				statsElapsed = 0.0f;
				action.statsChanged = true;
			}
			settled += deltaTime;
			if (!hasCaptureDir)
			{
				if (settled > 9000.0f)
				{
					setPage((page + 1) % pageCount);
					action.pageChanged = true;
					action.statsChanged = true;
				}
			}
			else if (!captured && !capturePending && settled > 700.0f)
				capturePending = true;
			else if (captured && settled > 450.0f)
			{
				if (page + 1 < pageCount)
				{
					setPage(page + 1);
					action.pageChanged = true;
					action.statsChanged = true;
				}
				else
					action.quit = true;
			}
			action.page = page;
			return action;
		}

		void captureDone()
		{
			capturePending = false;
			captured = true;
			settled = 0.0f;
		}
	};

	void compareState()
	{
		for (int captures = 0; captures < 2; ++captures)
		{
			EsRenderDemo* demo = es_render_demo_new(captures != 0);
			OldDemo old(captures != 0);
			for (int step = 0; step < 300; ++step)
			{
				const int delta = below(5) == 0 ? 0 : below(3) == 0 ? 450 + below(10)
				                                                    : 1 + below(1100);
				const EsRenderDemoUpdate action = es_render_demo_update(demo, delta);
				const OldDemo::Action expected = old.update(delta);
				check(action.statsChanged == expected.statsChanged && action.pageChanged == expected.pageChanged && action.quit == expected.quit && es_render_demo_page(demo) == expected.page && es_render_demo_capture_pending(demo) == old.capturePending, "the state of the demo");
				if (es_render_demo_capture_pending(demo) && below(2) == 0)
				{
					es_render_demo_captured(demo);
					old.captureDone();
				}
				if (below(50) == 0)
				{
					const int page = below(6) - 1;
					check(es_render_demo_set_page(demo, page) == old.setPage(page), "set page");
				}
			}
			es_render_demo_free(demo);
		}
	}
}   // namespace

int main()
{
	compareTexts();
	compareRects();
	compareFonts();
	for (int i = 0; i < 20000; ++i)
	{
		compareStats();
		compareState();
	}
	printf(failures == 0 ? "OK\n" : "%d FAILURES\n", failures);
	return failures == 0 ? 0 : 1;
}
