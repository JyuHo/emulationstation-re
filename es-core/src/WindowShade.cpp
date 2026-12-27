// The shade of the theme between the first page of the window and the others. A shader makes it once: its picture is kept
// until the pages change.
#include "Window.h"

#include "ThemeData.h"
#include "math/Transform4x4f.h"
#include "renderers/Renderer.h"

void Window::renderMenuBackgroundShader()
{
	auto menuBackground = ThemeData::getMenuTheme()->Background;

	const Renderer::ShaderInfo& info = menuBackground.shader;
	if (!info.path.empty())
	{
		if (mMenuBackgroundShaderTextureCache == (unsigned int)-1)
			Renderer::postProcessShader(info.path, 0, 0, Renderer::getScreenWidth(), Renderer::getScreenHeight(), info.parameters, &mMenuBackgroundShaderTextureCache);

		if (mMenuBackgroundShaderTextureCache != (unsigned int)-1)
		{
			Renderer::bindTexture(mMenuBackgroundShaderTextureCache);
			Renderer::setMatrix(Transform4x4f::Identity());

			int w = Renderer::getScreenWidth();
			int h = Renderer::getScreenHeight();

			Renderer::Vertex vertices[4];
			vertices[0] = { { (float)0, (float)0 }, { 0.0f, 1.0f }, 0xFFFFFFFF };
			vertices[1] = { { (float)0, (float)0 + h }, { 0.0f, 0.0f }, 0xFFFFFFFF };
			vertices[2] = { { (float)0 + w, (float)0 }, { 1.0f, 1.0f }, 0xFFFFFFFF };
			vertices[3] = { { (float)0 + w, (float)0 + h }, { 1.0f, 0.0f }, 0xFFFFFFFF };

			Renderer::drawTriangleStrips(&vertices[0], 4, Renderer::Blend::ONE, Renderer::Blend::ONE);
			Renderer::bindTexture(0);
		}
	}
	else
		resetMenuBackgroundShader();
}

void Window::resetMenuBackgroundShader()
{
	if (mMenuBackgroundShaderTextureCache != (unsigned int)-1)
	{
		Renderer::destroyTexture(mMenuBackgroundShaderTextureCache);
		mMenuBackgroundShaderTextureCache = -1;
	}
}
