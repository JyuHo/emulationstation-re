#include "guis/GuiRenderDemo.h"

// Rendering demo screen: lays out text, shapes, glass effects and statistic panels on four pages
// so the renderer and font pipeline can be checked on a device without a theme. The pages can be
// captured to disk for comparison, and the key handling in the header switches pages. Every
// component is rebuilt on size changes so the demo follows the current screen resolution.

#include "Window.h"
#include "components/RectangleComponent.h"
#include "components/TextComponent.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "Settings.h"
#include "Paths.h"
#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <SDL3/SDL_events.h>

#include <algorithm>
#include <sstream>

namespace
{
	const char* PAGE_NAMES[] = { "text", "shapes", "glass", "stats" };

	const char* yesNo(bool value)
	{
		return value ? "on" : "off";
	}
}   // namespace

GuiRenderDemo::GuiRenderDemo(Window* window, const std::string& captureDir)
    : GuiComponent(window), mWindow(window), mCaptureDir(captureDir)
{
	if (!mCaptureDir.empty() && !Utils::FileSystem::createDirectory(mCaptureDir))
		LOG(LogWarning) << "RenderDemo: could not create " << mCaptureDir;

	buildComponents();
	relayout();
	setPage(0);
	Renderer::invalidateFrame();
}

void GuiRenderDemo::buildComponents()
{
	const float w = (float)Renderer::getScreenWidth();
	const float h = (float)Renderer::getScreenHeight();

	const int titleSize = (int)Math::max(28.0f, h * 0.058f);
	const int bigSize = (int)Math::max(24.0f, h * 0.070f);
	const int bodySize = (int)Math::max(16.0f, h * 0.034f);
	const int smallSize = (int)Math::max(13.0f, h * 0.024f);

	auto addText = [this](int page, const std::string& text, float x, float y, float width, float height,
	                   int size, unsigned int color)
	{
		auto* component = new TextComponent(mWindow);
		component->setFont(Font::get(size));
		component->setText(text);
		component->setColor(color);
		component->setHorizontalAlignment(ALIGN_LEFT);
		component->setVerticalAlignment(ALIGN_TOP);
		addChild(component);
		mTexts.push_back({ page, component, Vector2f(x, y), Vector2f(width, height) });
		return component;
	};

	auto addRect = [this](int page, float x, float y, float width, float height)
	{
		auto* component = new RectangleComponent(mWindow);
		addChild(component);
		mRects.push_back({ page, component, Vector2f(x, y), Vector2f(width, height) });
		return component;
	};

	auto setInt = [](RectangleComponent* rect, const char* name, unsigned int value)
	{
		rect->setProperty(name, ThemeData::ThemeElement::Property(value));
	};
	auto setFloat = [](RectangleComponent* rect, const char* name, float value)
	{
		rect->setProperty(name, ThemeData::ThemeElement::Property(value));
	};
	auto setString = [](RectangleComponent* rect, const char* name, const std::string& value)
	{
		rect->setProperty(name, ThemeData::ThemeElement::Property(value));
	};

	// ---------------------------------------------------------------- page 0
	addText(0, "TEXT RENDERING", 0.06f, 0.08f, 0.86f, 0.0f, titleSize, 0xFFFFFFFF);
	addText(0, "Single-pass outline, shadow, letter spacing and shaped Arabic.", 0.06f, 0.15f, 0.86f, 0.0f, bodySize, 0xA0A6B8FF);

	auto* outline = addText(0, "OUTLINE / GLOW", 0.08f, 0.27f, 0.86f, 0.0f, bigSize, 0xFFFFFFFF);
	outline->setGlowColor(0x8B5CF6FF);
	outline->setGlowSize(5);

	auto* shadow = addText(0, "OFFSET SHADOW", 0.08f, 0.39f, 0.86f, 0.0f, bigSize, 0xFFFFFFFF);
	shadow->setGlowColor(0x7C3AEDFF);
	shadow->setGlowSize(3);
	shadow->setGlowOffset(20, 20);

	auto* spaced = addText(0, "LETTER SPACING", 0.08f, 0.51f, 0.86f, 0.0f, bigSize * 0.75f, 0xFFFFFFFF);
	spaced->setLetterSpacing(5.0f);

	addText(0, "ARABIC / HARFBUZZ SHAPING", 0.08f, 0.64f, 0.86f, 0.0f, smallSize, 0x8B5CF6FF);
	auto* arabic = addText(0, "مرحبا بكم في عالم الألعاب", 0.08f, 0.69f, 0.86f, 0.0f, bigSize, 0xFFFFFFFF);
	arabic->setGlowColor(0x22D3EEFF);
	arabic->setGlowSize(2);
	addText(0, "The Arabic line is shaped by HarfBuzz, not just reordered by FriBidi.", 0.08f, 0.80f, 0.86f, 0.0f, smallSize, 0xA0A6B8FF);

	// Detailed descriptions use the vertical auto-scroll shader. It must keep
	// the white text colour instead of sampling the R8 glyph atlas as RGBA.
	auto* autoScroll = addText(0, "Vertical auto-scroll uses the R8 glyph atlas and must stay white, not red.", 0.08f, 0.87f, 0.55f, 0.08f, smallSize, 0xFFFFFFFF);
	autoScroll->setAutoScroll(TextComponent::AutoScrollType::VERTICAL);

	// ---------------------------------------------------------------- page 1
	addText(1, "SHAPES & EFFECTS", 0.06f, 0.08f, 0.86f, 0.0f, titleSize, 0xFFFFFFFF);
	addText(1, "Rounded rectangles with gradients and inner/outer shadows.", 0.06f, 0.15f, 0.86f, 0.0f, bodySize, 0xA0A6B8FF);

	auto* gradient = addRect(1, 0.07f, 0.26f, 0.41f, 0.34f);
	setInt(gradient, "color", 0x5B2EFFE6);
	setInt(gradient, "colorEnd", 0x00C2FFE6);
	setString(gradient, "gradientType", "horizontal");
	setFloat(gradient, "roundCorners", 22.0f);
	setFloat(gradient, "borderSize", 1.0f);
	setInt(gradient, "borderColor", 0xFFFFFF40);
	setFloat(gradient, "outerShadowSize", 14.0f);
	setInt(gradient, "outerShadowColor", 0x00000090);
	addText(1, "GRADIENT + OUTER SHADOW", 0.10f, 0.31f, 0.35f, 0.0f, bodySize, 0xFFFFFFFF);

	auto* inner = addRect(1, 0.54f, 0.26f, 0.39f, 0.34f);
	setInt(inner, "color", 0xFFFFFF12);
	setFloat(inner, "roundCorners", 22.0f);
	setFloat(inner, "borderSize", 1.0f);
	setInt(inner, "borderColor", 0xFFFFFF50);
	setFloat(inner, "innerShadowSize", 16.0f);
	setInt(inner, "innerShadowColor", 0x000000C0);
	setFloat(inner, "outerShadowSize", 8.0f);
	setInt(inner, "outerShadowColor", 0x00000060);
	addText(1, "INNER SHADOW + BORDER", 0.57f, 0.31f, 0.33f, 0.0f, bodySize, 0xFFFFFFFF);

	addText(1, "These effects reuse border.glsl and need no extra image assets.", 0.07f, 0.68f, 0.86f, 0.0f, smallSize, 0xA0A6B8FF);

	// ---------------------------------------------------------------- page 2
	addText(2, "FROSTED GLASS", 0.06f, 0.08f, 0.86f, 0.0f, titleSize, 0xFFFFFFFF);
	addText(2, "The live screen behind this panel is blurred with a 5-pass Kawase filter.", 0.06f, 0.15f, 0.60f, 0.0f, bodySize, 0xE0E4F0FF);

	auto* glass = addRect(2, 0.12f, 0.34f, 0.55f, 0.38f);
	setInt(glass, "color", 0xFFFFFF10);
	setFloat(glass, "roundCorners", 24.0f);
	setFloat(glass, "borderSize", 1.0f);
	setInt(glass, "borderColor", 0xFFFFFF60);
	setFloat(glass, "innerShadowSize", 10.0f);
	setInt(glass, "innerShadowColor", 0x00000040);

	addText(2, "CONTROL CENTER STYLE", 0.16f, 0.40f, 0.48f, 0.0f, bigSize * 0.65f, 0xFFFFFFFF);
	addText(2, "Blur is computed from the current framebuffer and cached by the\non-demand renderer when the overlay is static.", 0.16f, 0.47f, 0.48f, 0.16f, bodySize, 0xC8CEDCFF);

	// ---------------------------------------------------------------- page 3
	addText(3, "RENDER STATS", 0.06f, 0.08f, 0.86f, 0.0f, titleSize, 0xFFFFFFFF);
	addText(3, "Live counters from the GL3/GLES3 renderer.", 0.06f, 0.15f, 0.86f, 0.0f, bodySize, 0xA0A6B8FF);
	mStatsText = addText(3, "", 0.07f, 0.24f, 0.86f, 0.50f, bodySize, 0xE0E4F0FF);
	addText(3, "F12 saves a PNG in the screenshots directory.", 0.07f, 0.86f, 0.86f, 0.0f, smallSize, 0x8B5CF6FF);

	// header/footer accents shared by every page
	for (int page = 0; page < PAGE_COUNT; page++)
	{
		std::string label = std::string("RENDER LAB  •  ") + std::to_string(page + 1) + "/" + std::to_string(PAGE_COUNT);
		addText(page, label, 0.04f, 0.035f, 0.86f, 0.0f, smallSize, 0x8B5CF6FF);
	}

	updateStats();
	(void)w;
}

void GuiRenderDemo::updateStats()
{
	const Renderer::RenderStats stats = Renderer::getRenderStats();

	std::ostringstream ss;
	ss << "Draw calls: " << stats.draws << "     Quads: " << stats.quads
	   << "     Single-quad: " << stats.singleQuadDraws << "     Indexed: " << stats.indexedDraws
	   << "\nPBO uploads: " << stats.pboUploads
	   << "\n\nRender on demand: " << yesNo(Settings::getInstance()->getBool("RenderOnDemand"))
	   << "     Video previews: " << yesNo(Settings::getInstance()->getBool("VideoPreviews"))
	   << "\nBackdrop blur: " << yesNo(Settings::getInstance()->getBool("MenuBackdropBlur"))
	   << "     Eco mode: " << yesNo(Settings::getInstance()->getBool("EcoMode"))
	   << "\n\nRenderer: " << Renderer::getDriverName()
	   << "\nScreenshots: " << Paths::getScreenShotPath();

	if (mStatsText != nullptr)
		mStatsText->setText(ss.str());
}

void GuiRenderDemo::relayout()
{
	const float w = (float)Renderer::getScreenWidth();
	const float h = (float)Renderer::getScreenHeight();

	for (auto& entry : mTexts)
	{
		entry.text->setPosition(entry.pos.x() * w, entry.pos.y() * h);
		entry.text->setSize(entry.size.x() * w, entry.size.y() * h);
		entry.text->setVisible(entry.page == mPage);
	}

	for (auto& entry : mRects)
	{
		entry.rect->setPosition(entry.pos.x() * w, entry.pos.y() * h);
		entry.rect->setSize(entry.size.x() * w, entry.size.y() * h);
		entry.rect->setVisible(entry.page == mPage);
	}
}

void GuiRenderDemo::setPage(int page)
{
	mPage = Math::clamp(page, 0, PAGE_COUNT - 1);
	mSettled = 0.0f;
	mCaptured = false;
	mCapturePending = false;
	relayout();
	updateStats();
	Renderer::invalidateFrame();
}

void GuiRenderDemo::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	relayout();
}

void GuiRenderDemo::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	mStatsElapsed += deltaTime;
	if (mPage == 3 && mStatsElapsed > 250.0f)
	{
		mStatsElapsed = 0.0f;
		updateStats();
	}

	mSettled += deltaTime;

	if (mCaptureDir.empty())
	{
		if (mSettled > 9000.0f)
			setPage((mPage + 1) % PAGE_COUNT);
	}
	else if (!mCaptured && !mCapturePending && mSettled > 700.0f)
	{
		mCapturePending = true;
	}
	else if (mCaptured && mSettled > 450.0f)
	{
		if (mPage + 1 < PAGE_COUNT)
			setPage(mPage + 1);
		else
		{
			SDL_Event quit;
			quit.type = SDL_EVENT_QUIT;
			SDL_PushEvent(&quit);
		}
	}

	Renderer::invalidateFrame();
}

void GuiRenderDemo::render(const Transform4x4f& parentTrans)
{
	const Transform4x4f trans = parentTrans * getTransform();
	Renderer::setMatrix(trans);

	const int width = Renderer::getScreenWidth();
	const int height = Renderer::getScreenHeight();

	if (mPage == 2)
	{
		// Paint a colourful abstract backdrop, then blur it. This makes the
		// effect visible even when the theme behind the demo is dark or has
		// not finished loading yet.
		Renderer::drawRect(0, 0, width, height, 0x101A2EFF);
		Renderer::drawRect(0, 0, width, height * 0.55f, 0x1E2A4AFF);

		const unsigned int colors[] = { 0x7C3AEDFF, 0x06B6D4FF, 0xF59E0BFF, 0xEC4899FF, 0x22C55EFF };
		for (int i = 0; i < 5; i++)
		{
			const float size = height * (0.18f + 0.05f * (i % 3));
			const float x = width * (0.08f + 0.19f * i);
			const float y = height * (0.18f + 0.08f * (i % 2));
			Renderer::drawSolidRectangle(x, y, size, size, colors[i], 0, 0, size / 2.0f);
		}
		Renderer::drawSolidRectangle(width * 0.62f, height * 0.18f, width * 0.30f, height * 0.26f, 0xFFFFFF22, 0, 0, 18.0f);

		Renderer::postProcessShader(":/shaders/kawase_blur_5pass.glslp", 0, 0, width, height, {});
		Renderer::setMatrix(trans);
		Renderer::drawRect(0, 0, width, height, 0x080A1040);
	}
	else
		Renderer::drawRect(0, 0, width, height, 0x080A10F0);

	Renderer::drawRect(0, 0, width, 2, 0x8B5CF6A0);
	Renderer::drawRect(0, height - 2, width, 2, 0x8B5CF640);

	GuiComponent::renderChildren(trans);

	if (mCapturePending && !Renderer::isFrameProbeActive())
	{
		const char* pageName = (mPage >= 0 && mPage < PAGE_COUNT) ? PAGE_NAMES[mPage] : "unknown";
		const std::string name = std::string("page-") + std::to_string(mPage + 1) + "-" + pageName + ".png";
		const std::string path = Utils::FileSystem::combine(mCaptureDir, name);

		if (Renderer::saveScreenShot(path))
			LOG(LogInfo) << "RenderDemo: wrote " << path;
		else
			LOG(LogError) << "RenderDemo: could not write " << path;

		mCapturePending = false;
		mCaptured = true;
		mSettled = 0.0f;
	}
}
