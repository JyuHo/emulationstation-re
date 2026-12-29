#pragma once
#ifndef ES_CORE_RESOURCES_FONT_H
#define ES_CORE_RESOURCES_FONT_H

#include "math/Vector2f.h"
#include "math/Vector2i.h"
#include "renderers/Renderer.h"
#include "ThemeData.h"
#include <memory>
#include <vector>

class TextCache;
struct EsDrawnText;
struct EsFont;

#define FONT_SIZE_MINI ((unsigned int)(0.030f * Math::min((int)Renderer::getScreenHeight(), (int)Renderer::getScreenWidth())))
#define FONT_SIZE_SMALL ((unsigned int)(0.035f * Math::min((int)Renderer::getScreenHeight(), (int)Renderer::getScreenWidth())))
#define FONT_SIZE_MEDIUM ((unsigned int)(0.045f * Math::min((int)Renderer::getScreenHeight(), (int)Renderer::getScreenWidth())))
#define FONT_SIZE_LARGE ((unsigned int)(0.085f * Math::min((int)Renderer::getScreenHeight(), (int)Renderer::getScreenWidth())))

#define FONT_PATH_LIGHT ":/ubuntu_condensed.ttf" 
#define FONT_PATH_REGULAR ":/ubuntu_condensed.ttf" 

enum Alignment
{
	ALIGN_LEFT = 0,
	ALIGN_CENTER = 1, // centers both horizontally and vertically
	ALIGN_RIGHT = 2,
	ALIGN_TOP = 3,
	ALIGN_BOTTOM = 4
};

// A font in one size. Its letters are drawn by FreeType when a text needs them, see es-utils/src/fonts.
class Font
{
  public:
	static std::shared_ptr<Font> get(int size, const std::string& path = getDefaultPath(), bool menuScaling = false);
	static void OnThemeChanged();

	virtual ~Font();
	Font(const Font&) = delete;
	Font& operator=(const Font&) = delete;

	Vector2f sizeText(const std::string& text, float lineSpacing = 1.5f, float letterSpacing = 0.0f);   // Returns the expected size of a string when rendered.  Extra spacing is applied to the Y axis.
	float getAlphabetWidth();
	TextCache* buildTextCache(const std::string& text, float offsetX, float offsetY, unsigned int color, float letterSpacing = 0.0f);
	TextCache* buildTextCache(const std::string& text, Vector2f offset, unsigned int color, float xLen, Alignment alignment = ALIGN_LEFT, float lineSpacing = 1.5f, float letterSpacing = 0.0f);

	void renderTextCache(TextCache* cache, bool verticesChanged = true);
	void renderTextCacheEx(TextCache* cache, const Transform4x4f& parentTrans, unsigned int mGlowSize, unsigned int mGlowColor, Vector2f& mGlowOffset, unsigned char mOpacity = 255);

	void renderGradientTextCache(TextCache* cache, unsigned int colorTop, unsigned int colorBottom, bool horz = false);

	std::string wrapText(const std::string& text, float xLen, float letterSpacing = 0.0f);                                                           // Inserts newlines into text to make it wrap properly.
	Vector2f sizeWrappedText(const std::string& text, float xLen, float lineSpacing = 1.5f, float letterSpacing = 0.0f);                             // Returns the expected size of a string after wrapping is applied.
	Vector2f getWrappedTextCursorOffset(const std::string& text, float xLen, size_t cursor, float lineSpacing = 1.5f, float letterSpacing = 0.0f);   // Returns the position of of the cursor after moving "cursor" characters.

	float getHeight(float lineSpacing = 1.5f) const;
	float getLetterHeight();

	// When the renderer closes and opens again. keepOnce: this one stays there the next time
	static void unloadAll();
	static void reloadAll();
	void keepOnce() const;
	void reload();

	bool isSame(const Font& other) const;
	const EsFont* rust() const   // for the components that are written in Rust
	{
		return mFont;
	}
	int getSize() const;
	inline const std::string& getPath() const { return mPath; }

	inline static const char* getDefaultPath() { return FONT_PATH_REGULAR; }

	static std::shared_ptr<Font> getFromTheme(const ThemeData::ThemeElement* elem, unsigned int properties, const std::shared_ptr<Font>& orig, bool menu = false);

	static size_t getTotalMemoryUsage(); // returns an approximation of total VRAM used by font textures (in bytes)

	static std::string processRTLText(const std::string& text);

  private:
	Font(int size, int drawn, const std::string& path);   // drawn: the size of the letters

	const int mSize;
	const std::string mPath;
	EsFont* mFont;
	float mAlphabetWidth = -1.0f;
};

// A text that is written once (Font::buildTextCache), and drawn at each frame (Font::renderTextCache).
class TextCache
{
  public:
	explicit TextCache(EsDrawnText* text);
	~TextCache();
	TextCache(const TextCache&) = delete;
	TextCache& operator=(const TextCache&) = delete;

	struct CacheMetrics
	{
		Vector2f size;
	} metrics;

	void setColor(unsigned int color);
	void setColors(unsigned int color, unsigned int extraColor);   // extraColor: of what is in brackets

	void setCustomShader(Renderer::ShaderInfo* shader);

	friend Font;

  private:
	const Renderer::ShaderInfo* shader() const;   // null if it has none

	EsDrawnText* mText;
	Renderer::ShaderInfo mShader;
};

#endif // ES_CORE_RESOURCES_FONT_H
