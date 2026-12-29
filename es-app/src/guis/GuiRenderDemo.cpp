#include "guis/GuiRenderDemo.h"

// Rendering demo screen: lays out text, shapes, glass effects and statistic panels on four pages
// so the renderer and font pipeline can be checked on a device without a theme. The pages can be
// captured to disk for comparison, and the timing and layout are in Rust (rust/es-utils/src/render_demo.rs).
// Every component is rebuilt on size changes so the demo follows the current screen resolution.

#include "Window.h"
#include "components/RectangleComponent.h"
#include "components/TextComponent.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "Settings.h"
#include "Paths.h"
#include "Log.h"
#include "es_rust_render_demo.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <SDL3/SDL_events.h>

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

GuiRenderDemo::GuiRenderDemo(Window* window, const std::string& captureDir)
    : GuiComponent(window), mWindow(window), mCaptureDir(captureDir), mState(es_render_demo_new(!captureDir.empty()))
{
	if (!mCaptureDir.empty() && !Utils::FileSystem::createDirectory(mCaptureDir))
		LOG(LogWarning) << "RenderDemo: could not create " << mCaptureDir;

	buildComponents();
	relayout();
	updateStats();
	Renderer::invalidateFrame();
}

GuiRenderDemo::~GuiRenderDemo()
{
	es_render_demo_free(mState);
}

void GuiRenderDemo::buildComponents()
{
	struct Builder
	{
		GuiRenderDemo* page;
		float height;
	};
	Builder builder = { this, (float)Renderer::getScreenHeight() };

	es_render_demo_texts(&builder, [](void* out, const EsRenderDemoText* def)
	    {
		    auto* builder = static_cast<Builder*>(out);
		    auto* page = builder->page;
		    auto* component = new TextComponent(page->mWindow);
		    component->setFont(Font::get(es_render_demo_font_size(def->font, builder->height)));
		    component->setText(text(def->text));
		    component->setColor(def->color);
		    component->setHorizontalAlignment(ALIGN_LEFT);
		    component->setVerticalAlignment(ALIGN_TOP);
		    if (def->glowSize > 0)
		    {
			    component->setGlowColor(def->glowColor);
			    component->setGlowSize(def->glowSize);
		    }
		    if (def->hasGlowOffset)
			    component->setGlowOffset(def->glowOffsetX, def->glowOffsetY);
		    if (def->letterSpacing > 0.0f)
			    component->setLetterSpacing(def->letterSpacing);
		    if (def->autoScrollVertical)
			    component->setAutoScroll(TextComponent::AutoScrollType::VERTICAL);
		    page->addChild(component);
		    page->mTexts.push_back({ def->page, component, Vector2f(def->x, def->y), Vector2f(def->width, def->height) });
		    if (def->isStats)
			    page->mStatsText = component; });

	es_render_demo_rects(&builder, [](void* out, const EsRenderDemoRect* def)
	    {
		    auto* page = static_cast<Builder*>(out)->page;
		    auto* component = new RectangleComponent(page->mWindow);
		    for (size_t i = 0; i < def->propertyCount; ++i)
		    {
			    const EsRenderDemoProperty& prop = def->properties[i];
			    const std::string name = text(prop.name);
			    switch (prop.kind)
			    {
			    case EsRenderDemoPropertyKind::Int:
				    component->setProperty(name, ThemeData::ThemeElement::Property(prop.integer));
				    break;
			    case EsRenderDemoPropertyKind::Float:
				    component->setProperty(name, ThemeData::ThemeElement::Property(prop.number));
				    break;
			    case EsRenderDemoPropertyKind::Text:
				    component->setProperty(name, ThemeData::ThemeElement::Property(text(prop.text)));
				    break;
			    }
		    }
		    page->addChild(component);
		    page->mRects.push_back({ def->page, component, Vector2f(def->x, def->y), Vector2f(def->width, def->height) }); });
}

void GuiRenderDemo::updateStats()
{
	const Renderer::RenderStats stats = Renderer::getRenderStats();
	const EsRenderDemoStats input = {
		stats.quads, stats.draws, stats.singleQuadDraws, stats.indexedDraws, stats.pboUploads,
		Settings::getInstance()->getBool("RenderOnDemand"),
		Settings::getInstance()->getBool("VideoPreviews"),
		Settings::getInstance()->getBool("MenuBackdropBlur"),
		Settings::getInstance()->getBool("EcoMode")
	};
	const std::string driver = Renderer::getDriverName();
	const std::string screenshots = Paths::getScreenShotPath();
	std::string text;
	es_render_demo_stats_text(&input, view(driver), view(screenshots), &text, append);

	if (mStatsText != nullptr)
		mStatsText->setText(text);
}

void GuiRenderDemo::relayout()
{
	const float width = (float)Renderer::getScreenWidth();
	const float height = (float)Renderer::getScreenHeight();
	const int page = es_render_demo_page(mState);

	for (auto& entry : mTexts)
	{
		entry.text->setPosition(entry.pos.x() * width, entry.pos.y() * height);
		entry.text->setSize(entry.size.x() * width, entry.size.y() * height);
		entry.text->setVisible(entry.page == page);
	}

	for (auto& entry : mRects)
	{
		entry.rect->setPosition(entry.pos.x() * width, entry.pos.y() * height);
		entry.rect->setSize(entry.size.x() * width, entry.size.y() * height);
		entry.rect->setVisible(entry.page == page);
	}
}

void GuiRenderDemo::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	relayout();
}

void GuiRenderDemo::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	const EsRenderDemoUpdate action = es_render_demo_update(mState, deltaTime);
	if (action.pageChanged)
		relayout();
	if (action.statsChanged)
		updateStats();
	if (action.quit)
	{
		SDL_Event quit;
		quit.type = SDL_EVENT_QUIT;
		SDL_PushEvent(&quit);
	}

	Renderer::invalidateFrame();
}

void GuiRenderDemo::render(const Transform4x4f& parentTrans)
{
	const Transform4x4f trans = parentTrans * getTransform();
	Renderer::setMatrix(trans);

	const int width = Renderer::getScreenWidth();
	const int height = Renderer::getScreenHeight();
	const int page = es_render_demo_page(mState);

	if (page == 2)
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

	if (es_render_demo_capture_pending(mState) && !Renderer::isFrameProbeActive())
	{
		std::string name;
		es_render_demo_capture_name(page, &name, append);
		const std::string path = Utils::FileSystem::combine(mCaptureDir, name);

		if (Renderer::saveScreenShot(path))
			LOG(LogInfo) << "RenderDemo: wrote " << path;
		else
			LOG(LogError) << "RenderDemo: could not write " << path;

		es_render_demo_captured(mState);
	}
}
