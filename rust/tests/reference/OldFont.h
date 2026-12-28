#pragma once
// The C++ code that es-utils/src/fonts replaced: Font*.cpp, as it was before any of it was in Rust. What it asks of ES is
// in OldFontParts.h. Only the empty line before a word that is longer than the lines is gone, and the letters are in the
// textures in the order of the Rust code, that has the same ones.

#include "OldFontParts.h"

namespace OldFont
{
class TextCache;
class TextureResource;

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

//A TrueType Font renderer that uses FreeType and OpenGL.
//The library is automatically initialized when it's needed.
class Font
{
public:
	static void initLibrary();

	static std::shared_ptr<Font> get(int size, const std::string& path = getDefaultPath(), bool menuScaling = false);
	static void OnThemeChanged();

	virtual ~Font();

	Vector2f sizeText(const std::string& text, float lineSpacing = 1.5f, float letterSpacing = 0.0f);   // Returns the expected size of a string when rendered.  Extra spacing is applied to the Y axis.
	float getAlphabetWidth()
	{
		if (mAlphabetWidth < 0.0f)
			mAlphabetWidth = sizeText("ABCDEFGHIJKLMNOPQRSTUVWXYZ").x();

		return mAlphabetWidth;
	}
	TextCache* buildTextCache(const std::string& text, float offsetX, float offsetY, unsigned int color, float letterSpacing = 0.0f);
	TextCache* buildTextCache(const std::string& text, Vector2f offset, unsigned int color, float xLen, Alignment alignment = ALIGN_LEFT, float lineSpacing = 1.5f, float letterSpacing = 0.0f);

	void renderTextCache(TextCache* cache, bool verticesChanged = true);
	void renderTextCacheEx(TextCache* cache, const Transform4x4f& parentTrans, unsigned int mGlowSize, unsigned int mGlowColor, Vector2f& mGlowOffset, unsigned char mOpacity = 255);

	void renderGradientTextCache(TextCache* cache, unsigned int colorTop, unsigned int colorBottom, bool horz = false);

	std::string wrapText(std::string text, float xLen, float letterSpacing = 0.0f);                                                                  // Inserts newlines into text to make it wrap properly.
	Vector2f sizeWrappedText(const std::string& text, float xLen, float lineSpacing = 1.5f, float letterSpacing = 0.0f);                             // Returns the expected size of a string after wrapping is applied.
	Vector2f getWrappedTextCursorOffset(const std::string& text, float xLen, size_t cursor, float lineSpacing = 1.5f, float letterSpacing = 0.0f);   // Returns the position of of the cursor after moving "cursor" characters.

	float getHeight(float lineSpacing = 1.5f) const;
	float getLetterHeight();

	bool unload();
	void reload();

	int getSize() const;
	inline const std::string& getPath() const { return mPath; }

	inline static const char* getDefaultPath() { return FONT_PATH_REGULAR; }

	size_t getMemoryUsage() const; // returns an approximation of VRAM used by this font's texture (in bytes)
	static size_t getTotalMemoryUsage(); // returns an approximation of total VRAM used by font textures (in bytes)

	static std::string processRTLText(const std::string& text);

  public:
	static FT_Library sLibrary;
	static std::map< std::pair<std::string, int>, std::weak_ptr<Font> > sFontMap;

	Font(int size, const std::string& path, bool menuScaling = false);

	class FontTexture
	{
	public:
		unsigned int textureId;
		int age;   // made one after the other
		Vector2i textureSize;

		Vector2i writePos;
		int rowHeight;

		FontTexture();
		~FontTexture();
		bool findEmpty(const Vector2i& size, Vector2i& cursor_out);

		// you must call initTexture() after creating a FontTexture to get a textureId
		void initTexture(); // initializes the OpenGL texture according to this FontTexture's settings, updating textureId
		void deinitTexture(); // deinitializes the OpenGL texture if any exists, is automatically called in the destructor
	};

	struct FontFace
	{
		const ResourceData data;
		FT_Face face;

		FontFace(ResourceData&& d, int size);
		virtual ~FontFace();
	};

	void rebuildTextures();

	std::vector<FontTexture*> mTextures;

	void getTextureForNewGlyph(const Vector2i& glyphSize, FontTexture*& tex_out, Vector2i& cursor_out);

	std::map< unsigned int, std::unique_ptr<FontFace> > mFaceCache;
	FT_Face getFaceForChar(unsigned int id, int* faceIndex = nullptr);
	FT_Face getFaceAtIndex(int index);
	void clearFaceCache();

	struct Glyph
	{
		FontTexture* texture;
		
		Vector2f texPos;
		Vector2f texSize; // in texels!

		Vector2f advance;
		Vector2f bearing;

		Vector2i cursor;
		Vector2i glyphSize;

		int faceIndex = -1;
		unsigned int glyphIndex = 0;
	};

	struct ShapedGlyph
	{
		unsigned int glyphIndex = 0;
		float xAdvance = 0.0f;
		float yAdvance = 0.0f;
		float xOffset = 0.0f;
		float yOffset = 0.0f;
	};

	Glyph* getGlyphForIndex(int faceIndex, unsigned int glyphIndex);
	bool shapeLine(const std::string& line, FT_Face face, std::vector<ShapedGlyph>& out);
	bool needsShaping(const std::string& text) const;
	Vector2f measureShapedText(const std::string& text, float lineSpacing, float letterSpacing);
	TextCache* buildShapedTextCache(const std::string& text, Vector2f offset, unsigned int color, float xLen, Alignment alignment, float lineSpacing, float letterSpacing);

	Glyph* mGlyphCacheArray[255]; // used to cache 255 first chars
	std::unordered_map<unsigned int, Glyph*> mGlyphMap;
	std::map<std::pair<int, unsigned int>, Glyph*> mGlyphIndexMap;

	Glyph* getGlyph(unsigned int id);

	int mMaxGlyphHeight;
	
	int mSize;
	const std::string mPath;
	bool mLoaded;
	float mAlphabetWidth;

	float getNewlineStartOffset(const std::string& text, const unsigned int& charStart, const float& xLen, const Alignment& alignment, float letterSpacing = 0.0f);

	friend TextCache;
};

struct TextImageSubstitute
{
	//Vector2f pos;
	//Vector2f size;
	// unsigned int character;

	Renderer::Vertex vertex[4];
	std::shared_ptr<TextureResource> texture;
};

// Used to store a sort of "pre-rendered" string.
// When a TextCache is constructed (Font::buildTextCache()), the vertices and texture coordinates of the string are calculated and stored in the TextCache object.
// Rendering a previously constructed TextCache (Font::renderTextCache) every frame is MUCH faster than rebuilding one every frame.
// Keep in mind you still need the Font object to render a TextCache (as the Font holds the OpenGL texture), and if a Font changes your TextCache may become invalid.
class TextCache
{
public:

	struct VertexList
	{
		std::vector<Renderer::Vertex> verts;
		unsigned int* textureIdPtr; // this is a pointer because the texture ID can change during deinit/reinit (when launching a game)
	};

	std::vector<VertexList> vertexLists;
	std::vector<TextImageSubstitute> imageSubstitutes;
	bool renderingGlow;

	Renderer::ShaderInfo customShader;

public:
	TextCache()
	{
		renderingGlow = false;
	}

	struct CacheMetrics
	{
		Vector2f size;
	} metrics;

	void setColor(unsigned int color);
	void setColors(unsigned int color, unsigned int extraColor);

	void setRenderingGlow(bool glow) { renderingGlow = glow; }
	void setCustomShader(Renderer::ShaderInfo* shader) { if (shader == nullptr) customShader.path = ""; else customShader = *shader; }

	friend Font;
};

// Extra transparent space around glyphs so the single-pass outline shader can
// sample neighbouring texels without picking up the next glyph.
constexpr int GLYPH_PADDING = 6;

// Characters replaced by a bundled fallback font when the main font lacks them.

inline bool isWhiteSpace(unsigned int c)
{
	return c == ' ' || c == '\n' || c == '\t' || c == '\v' || c == '\f' || c == '\r';
}

bool isBidiChar(char c);
std::string tryFastBidi(const std::string& text);

FT_Library Font::sLibrary = nullptr;   // shared FreeType library

int Font::getSize() const
{
	return mSize;   // scaled point size
}

std::map<std::pair<std::string, int>, std::weak_ptr<Font>> Font::sFontMap;   // font cache
std::map<unsigned int, std::string> substituableChars;                       // fallback glyphs

Font::FontFace::FontFace(ResourceData&& d, int size) : data(d)
{
	int err = FT_New_Memory_Face(sLibrary, data.ptr.get(), (FT_Long)data.length, 0, &face);   // load in memory
	if (!err)
		FT_Set_Pixel_Sizes(face, 0, size);   // requested size
	else
		face = nullptr;   // failed to open
}

Font::FontFace::~FontFace()
{
	if (face)
		FT_Done_Face(face);   // release FreeType face
}

void Font::initLibrary()
{
	if (sLibrary != nullptr)
		return;

	if (FT_Init_FreeType(&sLibrary))   // one library per process
	{
		sLibrary = nullptr;   // initialization failed
		LOG(LogError) << "Error initializing FreeType!";
	}
}

size_t Font::getMemoryUsage() const
{
	size_t memUsage = 0;

	for (auto tex : mTextures)
		memUsage += (tex->textureId != 0 ? tex->textureSize.x() * tex->textureSize.y() * 4 : 0);   // atlas bytes

	for (auto it = mFaceCache.cbegin(); it != mFaceCache.cend(); it++)
		memUsage += it->second->data.length;   // face file bytes

	return memUsage;
}

size_t Font::getTotalMemoryUsage()
{
	size_t total = 0;

	auto it = sFontMap.cbegin();
	while (it != sFontMap.cend())
	{
		if (it->second.expired())
		{
			it = sFontMap.erase(it);   // drop expired fonts
			continue;
		}

		total += it->second.lock()->getMemoryUsage();   // live font
		it++;
	}

	return total;
}

Font::Font(int size, const std::string& path, bool menuScaling) : mSize(size), mPath(path)
{
	mSize = size;
	// if(mSize > 160) mSize = 160; // maximize the font size while it is causing issues on linux

	// GPI
	float scale = menuScaling ? Renderer::ScreenSettings::menuFontScale() : Renderer::ScreenSettings::fontScale();
	if (scale > 0.0f && scale != 1.0f)
		mSize = size * scale;

	if (mSize == 0)
		mSize = 2;

	mLoaded = true;   // glyphs are available
	mMaxGlyphHeight = 0;
	mAlphabetWidth = -1.0f;

	if (!sLibrary)
		initLibrary();

	for (unsigned int i = 0; i < 255; i++)
		mGlyphCacheArray[i] = nullptr;   // ASCII cache

	// Glyphs load on demand: only the ASCII height is measured here, without textures
	for (unsigned int i = 32; i < 128; i++)
	{
		FT_Face face = getFaceForChar(i);
		if (face && !FT_Load_Char(face, i, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT))   // NOLINT(bugprone-signed-bitwise)
			mMaxGlyphHeight = std::max(mMaxGlyphHeight, static_cast<int>(face->glyph->bitmap.rows));
	}

	clearFaceCache();
}

Font::~Font()
{
	unload();

	for (auto tex : mTextures)
		delete tex;

	mTextures.clear();
}

void Font::reload()
{
	if (mLoaded)
		return;

	Renderer::bindTexture(0);   // unbind atlas
	rebuildTextures();
	clearFaceCache();
	Renderer::bindTexture(0);

	mLoaded = true;
}

bool Font::unload()
{
	if (mLoaded)
	{
		for (auto tex : mTextures)
			tex->deinitTexture();

		clearFaceCache();

		mLoaded = false;   // textures released
		return true;
	}

	return false;
}

std::shared_ptr<Font> Font::get(int size, const std::string& path, bool menuScaling)
{
	const std::string canonicalPath = Utils::FileSystem::getCanonicalPath(path);   // cache key

	float scale = menuScaling ? Renderer::ScreenSettings::menuFontScale() : Renderer::ScreenSettings::fontScale();
	int scaledSize = size * scale;

	std::pair<std::string, int> def(canonicalPath.empty() ? getDefaultPath() : canonicalPath, scaledSize);
	auto foundFont = sFontMap.find(def);
	if (foundFont != sFontMap.cend())
	{
		if (!foundFont->second.expired())
			return foundFont->second.lock();
	}

	std::shared_ptr<Font> font = std::shared_ptr<Font>(new Font(size, def.first, menuScaling));
	sFontMap[def] = std::weak_ptr<Font>(font);
	ResourceManager::getInstance()->addReloadable(font);
	return font;
}

Font::FontTexture::FontTexture()
{
	static int last = 0;
	age = ++last;
	textureId = 0;
	textureSize = Vector2i::Zero();
	writePos = Vector2i::Zero();
	rowHeight = 0;
}

Font::FontTexture::~FontTexture()
{
	deinitTexture();
}

std::vector<std::string> getFallbackFontPaths()
{
	std::vector<std::string> fallbackFonts = {
		":/fontawesome-webfont.ttf",
		":/DroidSansFallbackFull.ttf",   // japanese, chinese, present on Debian
		":/PyeojinGothic-Medium.ttf",    // korean font
		":/Vazirmatn-Regular.ttf",       // arabic
		":/Rubik-Regular.ttf"            // hebrew (https://fontmeme.com/polices/police-rubik-hebrew public domain)
	};

	std::vector<std::string> paths;

	for (const auto& font : fallbackFonts)
		if (ResourceManager::getInstance()->fileExists(font))
			paths.push_back(font);

	paths.shrink_to_fit();
	return paths;
}

#if defined(__x86_64__)
static std::map<std::string, ResourceData> globalTTFCache;
#endif

FT_Face Font::getFaceAtIndex(int index)
{
	const std::vector<std::string> fallbackFonts = getFallbackFontPaths();

	if (index < 0 || index > (int)fallbackFonts.size())
		return nullptr;

	auto fit = mFaceCache.find(index);
	if (fit != mFaceCache.cend())
		return fit->second->face;

	const std::string& path = (index == 0 ? mPath : fallbackFonts.at(index - 1));

#if defined(__x86_64__)
	auto itCache = globalTTFCache.find(path);
	if (itCache == globalTTFCache.cend())
	{
		ResourceData dataX = ResourceManager::getInstance()->getFileData(path);
		globalTTFCache.insert(std::pair<std::string, ResourceData>(path, dataX));
		itCache = globalTTFCache.find(path);
	}

	if (itCache == globalTTFCache.cend())
		return nullptr;

	mFaceCache[index] = std::unique_ptr<FontFace>(new FontFace(std::move(itCache->second), mSize));
#else
	ResourceData data = ResourceManager::getInstance()->getFileData(path);
	mFaceCache[index] = std::unique_ptr<FontFace>(new FontFace(std::move(data), mSize));
#endif

	fit = mFaceCache.find(index);
	return fit != mFaceCache.cend() ? fit->second->face : nullptr;
}

FT_Face Font::getFaceForChar(unsigned int id, int* faceIndex)
{
	const std::vector<std::string> fallbackFonts = getFallbackFontPaths();

	// look through our current font + fallback fonts to see if any have the glyph we're looking for
	for (unsigned int i = 0; i < fallbackFonts.size() + 1; i++)
	{
		FT_Face face = getFaceAtIndex(i);
		if (face == nullptr)
			continue;

		// i == 2 -> DroidSansFallbackFull
		// this font has a bug when handling Korean characters.
		if (i == 2 && Utils::String::isKorean(id))
			continue;

		if (FT_Get_Char_Index(face, id) != 0)
		{
			if (faceIndex != nullptr)
				*faceIndex = i;
			return face;
		}
	}

	// nothing has a valid glyph - return the "real" face so we get a "missing" character
	if (faceIndex != nullptr)
		*faceIndex = 0;
	return getFaceAtIndex(0);
}

void Font::clearFaceCache()
{
	mFaceCache.clear();
}

bool Font::FontTexture::findEmpty(const Vector2i& size, Vector2i& cursor_out)
{
	if (size.x() >= textureSize.x() || size.y() >= textureSize.y())
		return false;

	if (writePos.x() + size.x() + GLYPH_PADDING >= textureSize.x() && writePos.y() + rowHeight + size.y() + GLYPH_PADDING < textureSize.y())
	{
		// row full, but it should fit on the next row
		// move cursor to next row
		writePos = Vector2i(0, writePos.y() + rowHeight + GLYPH_PADDING);
		rowHeight = 0;
	}

	if (writePos.x() + size.x() + GLYPH_PADDING >= textureSize.x() || writePos.y() + size.y() + GLYPH_PADDING >= textureSize.y())
	{
		// nope, still won't fit
		return false;
	}

	cursor_out = writePos;
	writePos[0] += size.x() + GLYPH_PADDING;

	if (size.y() > rowHeight)
		rowHeight = size.y();

	return true;
}

void Font::FontTexture::initTexture()
{
	if (textureId == 0)
	{
		textureId = Renderer::createTexture(Renderer::Texture::ALPHA, true, false, textureSize.x(), textureSize.y(), nullptr);
		if (textureId == 0)
			LOG(LogError) << "FontTexture::initTexture() failed to create texture " << textureSize.x() << "x" << textureSize.y();
	}
}

void Font::FontTexture::deinitTexture()
{
	if (textureId != 0)
	{
		Renderer::destroyTexture(textureId);
		textureId = 0;
	}
}

void Font::getTextureForNewGlyph(const Vector2i& glyphSize, FontTexture*& tex_out, Vector2i& cursor_out)
{
	if (mTextures.size())
	{
		// check if the most recent texture has space
		tex_out = mTextures.back();

		// will this one work?
		if (tex_out->findEmpty(glyphSize, cursor_out))
			return;   // yes

		LOG(LogDebug) << "Glyph texture cache full, creating a new texture cache for " << Utils::FileSystem::getFileName(mPath) << " " << mSize << "pt";
	}

	// current textures are full,
	// make a new one
	FontTexture* tex = new FontTexture();

	// a square atlas sized from the font, as glyphs now arrive on demand
	int atlasSize = Math::min(1024, Math::max(mSize * 6, Math::max(glyphSize.x(), glyphSize.y()) + GLYPH_PADDING * 2));
	tex->textureSize = Vector2i(atlasSize, atlasSize);
	tex->initTexture();

	tex_out = tex;

	mTextures.push_back(tex);

	bool ok = tex_out->findEmpty(glyphSize, cursor_out);
	if (!ok)
	{
		LOG(LogError) << "Glyph too big to fit on a new texture (glyph size > " << tex_out->textureSize.x() << ", " << tex_out->textureSize.y() << ")!";
		mTextures.pop_back();   // do not keep a dangling pointer
		delete tex;
		tex_out = nullptr;
	}
}

Font::Glyph* Font::getGlyph(unsigned int id)
{
	if (id < 255)
	{
		// FCA Optimisation : array is faster than a map
		// When computing & displaying long descriptions in gamelist views, it can come here textsize*2 times per frame
		Glyph* fastCache = mGlyphCacheArray[id];
		if (fastCache != nullptr)                  // ASCII fast cache
			return fastCache;                      // already built
	}
	else
	{
		// is it already loaded?
		auto it = mGlyphMap.find(id);
		if (it != mGlyphMap.cend())     // unicode cache
			return it->second;
	}

	// nope, need to make a glyph
	int faceIndex = 0;
	FT_Face face = getFaceForChar(id, &faceIndex);                                                               // fallback face
	if (!face)
	{
		LOG(LogError) << "Could not find appropriate font face for character " << id << " for font " << mPath;
		return nullptr;
	}

	FT_GlyphSlot g = face->glyph;   // current slot

	if (FT_Load_Char(face, id, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT))                                                        // NOLINT(bugprone-signed-bitwise)
	{
		LOG(LogError) << "Could not find glyph for character " << id << " for font " << mPath << ", size " << mSize << "!";
		return nullptr;
	}

	Vector2i glyphSize(g->bitmap.width, g->bitmap.rows);

	FontTexture* tex = nullptr;
	Vector2i cursor;
	getTextureForNewGlyph(glyphSize, tex, cursor);

	// getTextureForNewGlyph can fail if the glyph is bigger than the max texture size (absurdly large font size)
	if (tex == nullptr)   // no atlas space
	{
		LOG(LogError) << "Could not create glyph for character " << id << " for font " << mPath << ", size " << mSize << " (no suitable texture found)!";
		return nullptr;
	}

	// create glyph
	Glyph* pGlyph = new Glyph();

	pGlyph->texture = tex;
	pGlyph->texPos = Vector2f((float)cursor.x() / (float)tex->textureSize.x(), (float)cursor.y() / (float)tex->textureSize.y());
	pGlyph->texSize = Vector2f((float)glyphSize.x() / (float)tex->textureSize.x(), (float)glyphSize.y() / (float)tex->textureSize.y());
	pGlyph->advance = Vector2f((float)g->metrics.horiAdvance / 64.0f, (float)g->metrics.vertAdvance / 64.0f);
	pGlyph->bearing = Vector2f((float)g->metrics.horiBearingX / 64.0f, (float)g->metrics.horiBearingY / 64.0f);
	pGlyph->cursor = cursor;
	pGlyph->glyphSize = glyphSize;
	pGlyph->faceIndex = faceIndex;
	pGlyph->glyphIndex = g->glyph_index;

	// upload glyph bitmap to texture
	if (glyphSize.x() > 0 && glyphSize.y() > 0)                                                                                                      // non-empty bitmap
		Renderer::updateTexture(tex->textureId, Renderer::Texture::ALPHA, cursor.x(), cursor.y(), glyphSize.x(), glyphSize.y(), g->bitmap.buffer);

	// mMaxGlyphHeight is measured once, in the constructor: glyphs now load on
	// demand, and the first ones must not change the height of the text
	mGlyphMap[id] = pGlyph;

	if (id < 255)
		mGlyphCacheArray[id] = pGlyph;

	// done
	return pGlyph;
}

Font::Glyph* Font::getGlyphForIndex(int faceIndex, unsigned int glyphIndex)
{
	const auto key = std::make_pair(faceIndex, glyphIndex);
	auto cached = mGlyphIndexMap.find(key);
	if (cached != mGlyphIndexMap.cend())   // index cache
		return cached->second;

	FT_Face face = getFaceAtIndex(faceIndex);
	if (face == nullptr)
		return nullptr;

	if (FT_Load_Glyph(face, glyphIndex, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT))   // NOLINT(bugprone-signed-bitwise)
	{
		LOG(LogError) << "Could not load shaped glyph " << glyphIndex << " for font " << mPath;
		return nullptr;
	}

	FT_GlyphSlot g = face->glyph;
	Vector2i glyphSize(g->bitmap.width, g->bitmap.rows);

	FontTexture* tex = nullptr;
	Vector2i cursor;
	getTextureForNewGlyph(glyphSize, tex, cursor);
	if (tex == nullptr)
		return nullptr;

	Glyph* pGlyph = new Glyph();
	pGlyph->texture = tex;
	pGlyph->texPos = Vector2f((float)cursor.x() / (float)tex->textureSize.x(), (float)cursor.y() / (float)tex->textureSize.y());
	pGlyph->texSize = Vector2f((float)glyphSize.x() / (float)tex->textureSize.x(), (float)glyphSize.y() / (float)tex->textureSize.y());
	pGlyph->advance = Vector2f((float)g->metrics.horiAdvance / 64.0f, (float)g->metrics.vertAdvance / 64.0f);
	pGlyph->bearing = Vector2f((float)g->metrics.horiBearingX / 64.0f, (float)g->metrics.horiBearingY / 64.0f);
	pGlyph->cursor = cursor;
	pGlyph->glyphSize = glyphSize;
	pGlyph->faceIndex = faceIndex;
	pGlyph->glyphIndex = glyphIndex;

	if (glyphSize.x() > 0 && glyphSize.y() > 0)
		Renderer::updateTexture(tex->textureId, Renderer::Texture::ALPHA, cursor.x(), cursor.y(), glyphSize.x(), glyphSize.y(), g->bitmap.buffer);

	mGlyphIndexMap[key] = pGlyph;
	return pGlyph;
}

// completely recreate the texture data for all textures based on mGlyphs information
void Font::rebuildTextures()
{
	// recreate OpenGL textures
	for (auto tex : mTextures)
		tex->initTexture();

	// reupload the texture data
	for (auto it = mGlyphMap.cbegin(); it != mGlyphMap.cend(); it++)
	{
		FT_Face face = getFaceForChar(it->first);
		FT_GlyphSlot glyphSlot = face->glyph;

		// load the glyph bitmap through FT
		FT_Load_Char(face, it->first, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT);   // NOLINT(bugprone-signed-bitwise)

		Glyph* glyph = it->second;

		// upload to texture
		Renderer::updateTexture(glyph->texture->textureId, Renderer::Texture::ALPHA,
		    glyph->cursor.x(), glyph->cursor.y(),
		    glyph->glyphSize.x(), glyph->glyphSize.y(),
		    glyphSlot->bitmap.buffer);
	}

	for (auto it = mGlyphIndexMap.cbegin(); it != mGlyphIndexMap.cend(); it++)
	{
		FT_Face face = getFaceAtIndex(it->first.first);
		if (face == nullptr || FT_Load_Glyph(face, it->first.second, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT))   // NOLINT(bugprone-signed-bitwise)
			continue;

		Glyph* glyph = it->second;
		Renderer::updateTexture(glyph->texture->textureId, Renderer::Texture::ALPHA,
		    glyph->cursor.x(), glyph->cursor.y(),
		    glyph->glyphSize.x(), glyph->glyphSize.y(),
		    face->glyph->bitmap.buffer);
	}
}

Vector2f Font::sizeText(const std::string& text, float lineSpacing, float letterSpacing)
{
#ifdef HAVE_HARFBUZZ
	if (needsShaping(text))                                           // Arabic/Hangul shaping
		return measureShapedText(text, lineSpacing, letterSpacing);
#endif

	float lineWidth = 0.0f;
	float highestWidth = 0.0f;

	const float lineHeight = getHeight(lineSpacing);

	float y = lineHeight;

	size_t i = 0;
	while (i < text.length())
	{
		unsigned int character = Utils::String::chars2Unicode(text, i);   // advances i

		if (substituableChars.find(character) != substituableChars.cend())   // fallback glyph
		{
			lineWidth += lineHeight + letterSpacing;
			continue;
		}

		if (character == '\n')   // line break
		{
			if (lineWidth > highestWidth)   // widest line
				highestWidth = lineWidth;

			lineWidth = 0.0f;
			y += lineHeight;
		}

		Glyph* glyph = getGlyph(character);
		if (glyph)
		{
			lineWidth += glyph->advance.x();
			if (character != '\n')
				lineWidth += letterSpacing;
		}
	}

	if (lineWidth > highestWidth)
		highestWidth = lineWidth;

	return Vector2f(highestWidth, y);
}

float Font::getHeight(float lineSpacing) const
{
	return mMaxGlyphHeight * lineSpacing;   // font height
}

float Font::getLetterHeight()
{
	Glyph* glyph = getGlyph('S');
	if (glyph != nullptr)
		return glyph->glyphSize.y();

	return mSize;
}

// Thanks eagle0wl'PR @ Retropie EmulationStation https://github.com/RetroPie/EmulationStation/pull/269/files
// Breaks up a normal string with newlines to make it fit xLen
std::string Font::wrapText(std::string text, float maxWidth, float letterSpacing)
{
	std::string out;

	int lastCursor = 0;

	while (text.length() > 0)   // find next cut-point
	{
		size_t cursor = 0;
		float lineWidth = 0.0f;
		size_t lastWhiteSpace = 0;
		while (lineWidth < maxWidth && cursor < text.length())
		{
			lastCursor = cursor;
			unsigned int c = Utils::String::chars2Unicode(text, cursor);

			if (c == (unsigned int)'\n' || c == (unsigned int)'\r')   // explicit break
				lineWidth = 0.0f;
			else
			{
				Glyph* glyph = getGlyph(c);
				if (glyph)
					lineWidth += glyph->advance.x() + letterSpacing;
			}

			if (isWhiteSpace(c))   // wrap point
				lastWhiteSpace = c == '\n' ? 0 : cursor;
		}

		if (cursor == text.length())   // arrived at end of text.
		{
			out += text;
			text.erase();
		}
		else   // need to cut at last whitespace or lacking that, the previous cursor.
		{
			size_t cut = (lastWhiteSpace != 0) ? lastWhiteSpace : lastCursor;
			if (cut == 0)
				break;

			out += text.substr(0, cut) + "\n";
			text.erase(0, cut);
			lineWidth = 0.0f;   // NOLINT(clang-analyzer-deadcode.DeadStores): reset for the next line
		}
	}

	return out;
}

Vector2f Font::sizeWrappedText(const std::string& text, float xLen, float lineSpacing, float letterSpacing)
{
	auto wrapped = wrapText(text, xLen, letterSpacing);
	return sizeText(wrapped, lineSpacing, letterSpacing);
}

Vector2f Font::getWrappedTextCursorOffset(const std::string& text, float xLen, size_t stop, float lineSpacing, float letterSpacing)
{
	std::string wrappedText = wrapText(text, xLen, letterSpacing);

	float lineWidth = 0.0f;
	float y = 0.0f;

	size_t wrapCursor = 0;
	size_t cursor = 0;
	while (cursor < stop)
	{
		unsigned int wrappedCharacter = Utils::String::chars2Unicode(wrappedText, wrapCursor);
		unsigned int character = Utils::String::chars2Unicode(text, cursor);

		if (wrappedCharacter == '\n' && character != '\n')
		{
			// this is where the wordwrap inserted a newline
			// reset lineWidth and increment y, but don't consume a cursor character
			lineWidth = 0.0f;
			y += getHeight(lineSpacing);

			cursor = Utils::String::prevCursor(text, cursor);   // unconsume
			continue;
		}

		if (character == '\n')
		{
			lineWidth = 0.0f;
			y += getHeight(lineSpacing);
			continue;
		}

		Glyph* glyph = getGlyph(character);
		if (glyph)
			lineWidth += glyph->advance.x() + letterSpacing;
	}

	return Vector2f(lineWidth, y);
}

//=============================================================================================================
// TextCache
//=============================================================================================================

float Font::getNewlineStartOffset(const std::string& text, const unsigned int& charStart, const float& xLen, const Alignment& alignment, float letterSpacing)
{
	switch (alignment)
	{
	case ALIGN_LEFT:
		return 0;
	case ALIGN_CENTER:
	{
		size_t endChar = text.find('\n', charStart);
		return (xLen - sizeText(text.substr(charStart, endChar != std::string::npos ? endChar - charStart : endChar), 1.5f, letterSpacing).x()) / 2.0f;
	}
	case ALIGN_RIGHT:
	{
		size_t endChar = text.find('\n', charStart);
		return xLen - (sizeText(text.substr(charStart, endChar != std::string::npos ? endChar - charStart : endChar), 1.5f, letterSpacing).x());
	}
	default:
		return 0;
	}
}

#ifdef HAVE_HARFBUZZ

TextCache* Font::buildShapedTextCache(const std::string& text, Vector2f offset, unsigned int color, float xLen, Alignment alignment, float lineSpacing, float letterSpacing)
{
	const float lineHeight = getHeight(lineSpacing);
	auto sampleGlyph = getGlyph('S');
	const float yTop = sampleGlyph ? sampleGlyph->bearing.y() : 35.0f;
	float y = offset[1] + (lineHeight + yTop) / 2.0f;

	std::map<FontTexture*, std::vector<Renderer::Vertex>, ByAge> vertMap;
	const unsigned int convertedColor = Renderer::convertColor(color);

	size_t start = 0;
	while (start <= text.length())
	{
		const size_t end = text.find('\n', start);
		const std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);

		int faceIndex = 0;
		FT_Face face = nullptr;
		size_t cursor = 0;
		while (cursor < line.length())
		{
			const unsigned int cp = Utils::String::chars2Unicode(line, cursor);
			if ((cp >= 0x0600 && cp <= 0x06FF) || (cp >= 0x0750 && cp <= 0x077F) ||
			    (cp >= 0x08A0 && cp <= 0x08FF) || (cp >= 0xFB50 && cp <= 0xFDFF) ||
			    (cp >= 0xFE70 && cp <= 0xFEFF))
			{
				face = getFaceForChar(cp, &faceIndex);
				break;
			}
		}

		if (face != nullptr)
		{
			std::vector<ShapedGlyph> shaped;
			if (shapeLine(line, face, shaped))
			{
				float width = 0.0f;
				for (const ShapedGlyph& glyph : shaped)
					width += glyph.xAdvance + letterSpacing;

				float x = offset[0];
				if (xLen > 0.0f)
				{
					if (alignment == ALIGN_CENTER)
						x += (xLen - width) / 2.0f;
					else if (alignment == ALIGN_RIGHT)
						x += xLen - width;
				}

				for (const ShapedGlyph& shapedGlyph : shaped)
				{
					Glyph* glyph = getGlyphForIndex(faceIndex, shapedGlyph.glyphIndex);
					if (glyph == nullptr)
						continue;

					std::vector<Renderer::Vertex>& verts = vertMap[glyph->texture];
					const size_t oldSize = verts.size();
					verts.resize(oldSize + 6);
					Renderer::Vertex* vertices = verts.data() + oldSize;

					const float glyphX = x + shapedGlyph.xOffset + glyph->bearing.x();
					const float glyphY = y - shapedGlyph.yOffset - glyph->bearing.y();

					vertices[1] = { { glyphX, glyphY }, { glyph->texPos.x(), glyph->texPos.y() }, convertedColor };
					vertices[2] = { { glyphX, glyphY + glyph->glyphSize.y() }, { glyph->texPos.x(), glyph->texPos.y() + glyph->texSize.y() }, convertedColor };
					vertices[3] = { { glyphX + glyph->glyphSize.x(), glyphY }, { glyph->texPos.x() + glyph->texSize.x(), glyph->texPos.y() }, convertedColor };
					vertices[4] = { { glyphX + glyph->glyphSize.x(), glyphY + glyph->glyphSize.y() }, { glyph->texPos.x() + glyph->texSize.x(), glyph->texPos.y() + glyph->texSize.y() }, convertedColor };

					for (int i = 1; i < 5; ++i)
						if (!Settings::getInstance()->getBool("TextSubpixel"))
							vertices[i].pos.round();

					vertices[0] = vertices[1];
					vertices[5] = vertices[4];

					x += shapedGlyph.xAdvance + letterSpacing;
				}
			}
		}

		y += lineHeight;

		if (end == std::string::npos)
			break;
		start = end + 1;
	}

	TextCache* cache = new TextCache();
	cache->vertexLists.resize(vertMap.size());
	cache->metrics = { measureShapedText(text, lineSpacing, letterSpacing) };

	unsigned int i = 0;
	for (auto it = vertMap.cbegin(); it != vertMap.cend(); it++)
	{
		TextCache::VertexList& vertList = cache->vertexLists.at(i);
		vertList.textureIdPtr = &it->first->textureId;
		vertList.verts = it->second;
		i++;
	}

	clearFaceCache();
	return cache;
}
#endif

#ifdef HAVE_HARFBUZZ

bool Font::needsShaping(const std::string& text) const
{
	bool hasArabic = false;
	size_t cursor = 0;

	while (cursor < text.length())
	{
		unsigned int cp = Utils::String::chars2Unicode(text, cursor);

		if ((cp >= 0x0600 && cp <= 0x06FF) ||
		    (cp >= 0x0750 && cp <= 0x077F) ||
		    (cp >= 0x08A0 && cp <= 0x08FF) ||
		    (cp >= 0xFB50 && cp <= 0xFDFF) ||
		    (cp >= 0xFE70 && cp <= 0xFEFF))
		{
			hasArabic = true;
			continue;
		}

		// HarfBuzz is not a bidi algorithm. Keep mixed Latin/digit lines on
		// the existing FriBidi path instead of reversing the Latin run.
		if ((cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') || (cp >= '0' && cp <= '9'))
			return false;

		if (substituableChars.find(cp) != substituableChars.cend())
			return false;
	}

	return hasArabic;
}

bool Font::shapeLine(const std::string& line, FT_Face face, std::vector<ShapedGlyph>& out)
{
	out.clear();
	if (line.empty() || face == nullptr || face->size == nullptr)
		return false;

	const float unitsPerEm = face->units_per_EM > 0 ? (float)face->units_per_EM : 1.0f;
	const float ppemX = (float)face->size->metrics.x_ppem;
	const float ppemY = (float)face->size->metrics.y_ppem;

	hb_font_t* font = hb_ft_font_create_referenced(face);
	if (font == nullptr)
		return false;

	hb_buffer_t* buffer = hb_buffer_create();
	hb_buffer_add_utf8(buffer, line.c_str(), (int)line.length(), 0, (int)line.length());
	hb_buffer_set_direction(buffer, HB_DIRECTION_RTL);
	hb_buffer_guess_segment_properties(buffer);

	hb_shape(font, buffer, nullptr, 0);

	unsigned int count = 0;
	hb_glyph_info_t* info = hb_buffer_get_glyph_infos(buffer, &count);
	hb_glyph_position_t* positions = hb_buffer_get_glyph_positions(buffer, &count);

	for (unsigned int i = 0; i < count; i++)
	{
		ShapedGlyph glyph;
		glyph.glyphIndex = info[i].codepoint;
		glyph.xAdvance = positions[i].x_advance * ppemX / unitsPerEm;
		glyph.yAdvance = positions[i].y_advance * ppemY / unitsPerEm;
		glyph.xOffset = positions[i].x_offset * ppemX / unitsPerEm;
		glyph.yOffset = positions[i].y_offset * ppemY / unitsPerEm;
		out.push_back(glyph);
	}

	hb_buffer_destroy(buffer);
	hb_font_destroy(font);
	return !out.empty();
}

Vector2f Font::measureShapedText(const std::string& text, float lineSpacing, float letterSpacing)
{
	const float lineHeight = getHeight(lineSpacing);
	float highestWidth = 0.0f;
	float y = 0.0f;

	size_t start = 0;
	while (start <= text.length())
	{
		const size_t end = text.find('\n', start);
		const std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
		y += lineHeight;

		int faceIndex = 0;
		FT_Face face = nullptr;
		size_t cursor = 0;
		while (cursor < line.length())
		{
			const unsigned int cp = Utils::String::chars2Unicode(line, cursor);
			if ((cp >= 0x0600 && cp <= 0x06FF) || (cp >= 0x0750 && cp <= 0x077F) ||
			    (cp >= 0x08A0 && cp <= 0x08FF) || (cp >= 0xFB50 && cp <= 0xFDFF) ||
			    (cp >= 0xFE70 && cp <= 0xFEFF))
			{
				face = getFaceForChar(cp, &faceIndex);
				break;
			}
		}

		if (face != nullptr)
		{
			std::vector<ShapedGlyph> glyphs;
			if (shapeLine(line, face, glyphs))
			{
				float width = 0.0f;
				for (const ShapedGlyph& glyph : glyphs)
					width += glyph.xAdvance + letterSpacing;
				highestWidth = Math::max(highestWidth, width);
			}
		}

		if (end == std::string::npos)
			break;
		start = end + 1;
	}

	return Vector2f(highestWidth, y);
}
#endif

// NOLINTBEGIN(bugprone-signed-bitwise, bugprone-signed-char-misuse)
bool isBidiChar(char c)
{
	return (c & 0xE0) == 0xC0 && (c & 0x10) == 0x10;
}

std::string Font::processRTLText(const std::string& text)
{
#ifdef HAVE_FRIBIDI
	if (text.empty())
		return text;

	std::vector<std::string> lines = Utils::String::split(text, '\n', false);
	std::string result;

	for (size_t i = 0; i < lines.size(); ++i)
	{
		const std::string& line = lines[i];

		if (!line.empty())
		{
			size_t len = line.length();

			// 1. Convert UTF-8 to UTF-32 for FriBidi
			std::vector<FriBidiChar> unicode_in(len + 1);
			std::vector<FriBidiChar> unicode_out(len + 1);
			int ulen = fribidi_charset_to_unicode(FRIBIDI_CHAR_SET_UTF8, line.c_str(), len, unicode_in.data());

			// 2. Apply FriBidi for shaping + reorganisation BiDi
			FriBidiParType base_dir = FRIBIDI_PAR_ON;   // auto dectect, to apply ponctuation depending on the language
			fribidi_boolean ok = fribidi_log2vis(unicode_in.data(), ulen, &base_dir, unicode_out.data(), nullptr, nullptr, nullptr);

			if (ok)
			{
				// 3. Convert UTF-32 to UTF-8 for es
				std::vector<char> utf8_out(len * 4 + 1);
				int out_len = fribidi_unicode_to_charset(FRIBIDI_CHAR_SET_UTF8, unicode_out.data(), ulen, utf8_out.data());
				result += std::string(utf8_out.data(), out_len);
			}
			else
			{
				result += line;
			}
		}

		if (i < lines.size() - 1)
			result += '\n';
	}

	return result;
#else
	return text;
#endif
}

std::string tryFastBidi(const std::string& text)
{
	std::string ret = "";

	size_t lastCursor = 0;
	size_t i = 0;
	while (i < text.length())
	{
		const char& c = text[i];

		if ((c & 0xE0) == 0xC0)
		{
			if (isBidiChar(c))
			{
				ret.insert(lastCursor, text.substr(i + 1, 1));
				ret.insert(lastCursor, text.substr(i, 1));
				i += 2;
			}
			else
			{
				ret += text[i++];
				ret += text[i++];
				lastCursor = i;
			}
		}
		else if ((c & 0xF0) == 0xE0)
		{
			ret += text[i++];
			ret += text[i++];
			ret += text[i++];
			lastCursor = i;
		}
		else if ((c & 0xF8) == 0xF0)
		{
			ret += text[i++];
			ret += text[i++];
			ret += text[i++];
			ret += text[i++];
			lastCursor = i;
		}
		else
		{
			if (c == 32 && i + 1 < text.length() && isBidiChar(text[i + 1]) && i > 1 && isBidiChar(text[i - 2]))
			{
				ret.insert(lastCursor, text.substr(i, 1));
				i++;
			}
			else
			{
				ret += text[i++];
				lastCursor = i;
			}
		}
	}

	return ret;
}
// NOLINTEND(bugprone-signed-bitwise, bugprone-signed-char-misuse)

void Font::renderTextCacheEx(TextCache* cache, const Transform4x4f& parentTrans, unsigned int mGlowSize, unsigned int mGlowColor, Vector2f& mGlowOffset, unsigned char mOpacity)
{
	if ((mGlowColor & 0xFFu) != 0u && mGlowSize > 0)
	{
		const bool shadow = mGlowOffset != Vector2f::Zero();
		const unsigned int glowColor = (mGlowColor & 0xFFFFFF00u) |
		    (unsigned char)((mGlowColor & 0xFFu) * (mOpacity / 255.0f));

		Renderer::ShaderInfo outlineShader;
		outlineShader.path = ":/shaders/text-outline.glsl";
		// A shadow is a translated copy of the glyphs; shifting UVs inside the
		// atlas would sample the neighbouring glyph instead. The shader is only
		// used for a centred outline, and for the solid shadow with radius 0.
		outlineShader.parameters["outlineSize"] = shadow ? "0" : std::to_string(std::min((int)mGlowSize, GLYPH_PADDING));
		outlineShader.parameters["outlineColor"] = Utils::String::toHexString(glowColor);
		outlineShader.parameters["shadowColor"] = Utils::String::toHexString(glowColor);
		outlineShader.parameters["shadowOffset"] = "0 0";

		Transform4x4f glowTrans = parentTrans;
		if (shadow)
			glowTrans.translate(mGlowOffset.x(), mGlowOffset.y());
		if (!Settings::getInstance()->getBool("TextSubpixel"))
			glowTrans.round();
		Renderer::setMatrix(glowTrans);

		// One pass over the glyph textures replaces the old 4..8N+1 full text
		// draws for an outline, and one translated draw handles a shadow.
		int tex = -1;
		for (auto& vertex : cache->vertexLists)
		{
			if (vertex.textureIdPtr == nullptr || *vertex.textureIdPtr == 0)
				continue;

			if (tex != (int)*vertex.textureIdPtr)
			{
				tex = *vertex.textureIdPtr;
				Renderer::bindTexture(tex);
			}

			vertex.verts[0].customShader = &outlineShader;
			Renderer::drawTriangleStrips(vertex.verts.data(), (unsigned int)vertex.verts.size(),
			    Renderer::Blend::SRC_ALPHA, Renderer::Blend::ONE_MINUS_SRC_ALPHA, true);
			vertex.verts[0].customShader = nullptr;
		}
	}

	auto trans = parentTrans;
	if (!Settings::getInstance()->getBool("TextSubpixel"))
		trans.round();
	Renderer::setMatrix(trans);
	renderTextCache(cache);
}

void Font::renderTextCache(TextCache* cache, bool verticesChanged)
{
	if (cache == nullptr)
	{
		LOG(LogError) << "Attempted to draw nullptr TextCache!";
		return;
	}

	int tex = -1;

	for (auto& vertex : cache->vertexLists)
	{
		if (vertex.textureIdPtr == nullptr)
			continue;

		if (tex != (int)*vertex.textureIdPtr)
		{
			tex = *vertex.textureIdPtr;
			Renderer::bindTexture(tex);
		}

		if (tex != 0)
		{
			vertex.verts[0].customShader = cache->customShader.path.empty() ? nullptr : &cache->customShader;
			Renderer::drawTriangleStrips(&vertex.verts[0], vertex.verts.size(), Renderer::Blend::SRC_ALPHA, Renderer::Blend::ONE_MINUS_SRC_ALPHA, cache->vertexLists.size() > 1 || verticesChanged);
			vertex.verts[0].customShader = nullptr;
		}
	}

	if (cache->renderingGlow || !verticesChanged)
		return;

	for (auto sub : cache->imageSubstitutes)
	{
		if (sub.texture && sub.texture->bind())
		{
			if (Settings::DebugImage())
				Renderer::drawRect(
				    sub.vertex[0].pos.x(),
				    sub.vertex[0].pos.y(),
				    sub.vertex[3].pos.x() - sub.vertex[0].pos.x(),
				    sub.vertex[3].pos.x() - sub.vertex[0].pos.x(),
				    0xFF000033, 0xFF000033);

			Renderer::drawTriangleStrips(&sub.vertex[0], 4);
		}
	}
}

void Font::renderGradientTextCache(TextCache* cache, unsigned int colorTop, unsigned int colorBottom, bool horz)
{
	if (cache == nullptr)
	{
		LOG(LogError) << "Attempted to draw nullptr TextCache!";
		return;
	}

	for (auto it = cache->vertexLists.cbegin(); it != cache->vertexLists.cend(); it++)
	{
		if (*it->textureIdPtr == 0)
			continue;

		std::vector<Renderer::Vertex> vxs;
		vxs.resize(it->verts.size());

		float maxY = -1;

		for (int i = 0; i < (int)it->verts.size(); i += 6)
			if (maxY == -1 || maxY < it->verts[i + 2].pos.y())
				maxY = it->verts[i + 2].pos.y();

		for (int i = 0; i < (int)it->verts.size(); i += 6)
		{
			float topOffset = it->verts[i + 1].pos.y();
			float bottomOffset = it->verts[i + 2].pos.y();

			float topPercent = (maxY == 0 ? 1.0 : topOffset / maxY);
			float bottomPercent = (maxY == 0 ? 1.0 : bottomOffset / maxY);

			const unsigned int colorT = Renderer::mixColors(colorTop, colorBottom, topPercent);
			const unsigned int colorB = Renderer::mixColors(colorTop, colorBottom, bottomPercent);

			vxs[i + 1] = it->verts[i + 1];
			vxs[i + 1].col = colorT;

			vxs[i + 2] = it->verts[i + 2];
			vxs[i + 2].col = colorB;

			vxs[i + 3] = it->verts[i + 3];
			vxs[i + 3].col = colorT;

			vxs[i + 4] = it->verts[i + 4];
			vxs[i + 4].col = colorB;

			// make duplicates of first and last vertex so this can be rendered as a triangle strip
			vxs[i + 0] = vxs[i + 1];
			vxs[i + 5] = vxs[i + 4];
		}

		Renderer::bindTexture(*it->textureIdPtr);
		Renderer::drawTriangleStrips(&vxs[0], vxs.size());
	}
}

TextCache* Font::buildTextCache(const std::string& _text, Vector2f offset, unsigned int color, float xLen, Alignment alignment, float lineSpacing, float letterSpacing)
{
#ifdef HAVE_HARFBUZZ
	if (needsShaping(_text))
		return buildShapedTextCache(_text, offset, color, xLen, alignment, lineSpacing, letterSpacing);
#endif

#ifdef HAVE_FRIBIDI
	std::string text = EsLocale::isRTL() ? processRTLText(_text) : _text;
#else
	std::string text = EsLocale::isRTL() ? tryFastBidi(_text) : _text;
#endif
	getGlyph('S');   // before the others, as the Rust code
	float x = offset[0] + (xLen != 0 ? getNewlineStartOffset(text, 0, xLen, alignment, letterSpacing) : 0);

	auto glyph = getGlyph('S');
	float yTop = glyph ? glyph->bearing.y() : 35;
	float yBot = getHeight(lineSpacing);
	float yDecal = (yBot + yTop) / 2.0f;
	float y = offset[1] + (yBot + yTop) / 2.0f;

	// vertices by texture
	std::map<FontTexture*, std::vector<Renderer::Vertex>, ByAge> vertMap;

	// Where the text goes on after each tab: every column starts after its widest text in all the lines
	std::vector<float> tabStops;
	size_t tabIndex = 0;

	if (alignment == ALIGN_LEFT && text.find('\t') != std::string::npos)
	{
		float width = 0;
		size_t pos = 0;
		while (pos < text.length())
		{
			unsigned int character = Utils::String::chars2Unicode(text, pos);   // also advances cursor
			if (character == '\n')
			{
				tabIndex = 0;
				width = 0;
			}
			else if (character == '\t')
			{
				if (tabIndex == tabStops.size())
					tabStops.push_back(0);

				tabStops[tabIndex] = Math::max(tabStops[tabIndex], width);
				tabIndex++;
				width = 0;
			}
			else if (character == 0 || character == '\r')
				continue;
			else if (substituableChars.find(character) != substituableChars.cend())
				width += yBot;
			else if (auto glyph = getGlyph(character))
				width += glyph->advance.x() + letterSpacing;
		}

		float stop = x;
		for (float& column : tabStops)
		{
			stop += column + Renderer::getScreenWidth() * 0.01f;
			column = stop;
		}
	}

	std::vector<TextImageSubstitute> imageSubstitutes;

	bool inParenthesis = false;
	bool inBlock = false;

	FT_Face previousFace = nullptr;
	FT_UInt previousGlyphIndex = 0;

	tabIndex = 0;
	size_t cursor = 0;
	while (cursor < text.length())
	{
		unsigned int character = Utils::String::chars2Unicode(text, cursor);   // also advances cursor

		auto it = substituableChars.find(character);
		if (it != substituableChars.cend() && ResourceManager::getInstance()->fileExists(it->second))
		{
			auto padding = (yTop / 4.0f);

			// MaxSizeInfo mx(yBot - (2.0f * padding), yBot - (2.0f * padding));

			TextImageSubstitute is;
			is.texture = TextureResource::get(it->second, true, true, true, false, true /*, &mx*/);
			if (is.texture != nullptr)
			{
				Renderer::Rect rect(
				    x,
				    y - yDecal + padding,
				    yBot - (2.0f * padding),
				    yBot - padding);

				auto imgSize = is.texture->getPhysicalSize();
				auto sz = ImageIO::adjustPictureSize(Vector2i(imgSize.x(), imgSize.y()), Vector2i(rect.w, rect.h));

				Renderer::Rect rc(
				    rect.x + (rect.w / 2.0f) - (sz.x() / 2.0f),
				    rect.y + (rect.h / 2.0f) - (sz.y() / 2.0f),
				    sz.x(),
				    sz.y());

				unsigned int vertexColor = Renderer::convertColor(0xFFFFFF00u | (color & 0xFFu));

				is.vertex[0] = { { (float)rc.x, (float)rc.y + rc.h }, { 0.0f, 0.0f }, vertexColor };
				is.vertex[1] = { { (float)rc.x, (float)rc.y }, { 0.0f, 1.0f }, vertexColor };
				is.vertex[2] = { { (float)rc.x + rc.w, (float)rc.y + rc.h }, { 1.0f, 0.0f }, vertexColor };
				is.vertex[3] = { { (float)rc.x + rc.w, (float)rc.y }, { 1.0f, 1.0f }, vertexColor };

				imageSubstitutes.push_back(is);

				x += yBot - (2.0f * padding);
				continue;
			}
		}

		Glyph* glyph;

		// invalid character
		if (character == 0)
			continue;

		if (character == '\r')
			continue;

		if (character == '\n')
		{
			tabIndex = 0;
			previousFace = nullptr;
			previousGlyphIndex = 0;
			y += getHeight(lineSpacing);
			x = offset[0] + (xLen != 0 ? getNewlineStartOffset(text, (unsigned int)cursor /* cursor is already advanced */, xLen, alignment, letterSpacing) : 0);
			continue;
		}

		if (character == '\t')
		{
			if (tabIndex < tabStops.size())
			{
				x = tabStops[tabIndex++];
				previousFace = nullptr;
				previousGlyphIndex = 0;
				continue;
			}

			character = ' ';
		}

		if (character == '(')
			inParenthesis = true;
		else if (character == ')')
			inParenthesis = false;

		if (character == '[')
			inBlock = true;
		else if (character == ']')
			inBlock = false;

		glyph = getGlyph(character);
		if (glyph == nullptr)
			continue;

		FT_Face glyphFace = getFaceForChar(character);
		FT_UInt glyphIndex = glyphFace != nullptr ? FT_Get_Char_Index(glyphFace, character) : 0;
		float kerning = 0.0f;

		if (glyphFace != nullptr && previousFace == glyphFace && previousGlyphIndex != 0 && glyphIndex != 0)
		{
			FT_Vector delta;
			if (FT_Get_Kerning(glyphFace, previousGlyphIndex, glyphIndex, FT_KERNING_DEFAULT, &delta) == 0)
				kerning = delta.x / 64.0f;
		}

		std::vector<Renderer::Vertex>& verts = vertMap[glyph->texture];
		size_t oldVertSize = verts.size();
		verts.resize(oldVertSize + 6);
		Renderer::Vertex* vertices = verts.data() + oldVertSize;

		const float glyphStartX = x + kerning + glyph->bearing.x();
		const unsigned int convertedColor = Renderer::convertColor(color);

		vertices[1] = { { glyphStartX, y - glyph->bearing.y() }, { glyph->texPos.x(), glyph->texPos.y() }, convertedColor };
		vertices[2] = { { glyphStartX, y - glyph->bearing.y() + (glyph->glyphSize.y()) }, { glyph->texPos.x(), glyph->texPos.y() + glyph->texSize.y() }, convertedColor };
		vertices[3] = { { glyphStartX + glyph->glyphSize.x(), y - glyph->bearing.y() }, { glyph->texPos.x() + glyph->texSize.x(), glyph->texPos.y() }, convertedColor };
		vertices[4] = { { glyphStartX + glyph->glyphSize.x(), y - glyph->bearing.y() + (glyph->glyphSize.y()) }, { glyph->texPos.x() + glyph->texSize.x(), glyph->texPos.y() + glyph->texSize.y() }, convertedColor };

		// round vertices
		for (int i = 1; i < 5; ++i)
		{
			vertices[i].pos.round();

			if (inParenthesis || inBlock || character == ']' || character == ')')
				vertices[i].saturation = 0.0f;
			else
				vertices[i].saturation = 1.0f;
		}

		// make duplicates of first and last vertex so this can be rendered as a triangle strip
		vertices[0] = vertices[1];
		vertices[5] = vertices[4];

		// advance
		x += kerning + glyph->advance.x() + letterSpacing;

		previousFace = glyphFace;
		previousGlyphIndex = glyphIndex;
	}

	// TextCache::CacheMetrics metrics = { sizeText(text, lineSpacing) };

	TextCache* cache = new TextCache();
	cache->vertexLists.resize(vertMap.size());
	cache->metrics = { sizeText(text, lineSpacing, letterSpacing) };
	cache->imageSubstitutes = imageSubstitutes;

	unsigned int i = 0;
	for (auto it = vertMap.cbegin(); it != vertMap.cend(); it++)
	{
		TextCache::VertexList& vertList = cache->vertexLists.at(i);

		vertList.textureIdPtr = &it->first->textureId;
		vertList.verts = it->second;
		i++;
	}

	clearFaceCache();

	return cache;
}

TextCache* Font::buildTextCache(const std::string& text, float offsetX, float offsetY, unsigned int color, float letterSpacing)
{
	return buildTextCache(text, Vector2f(offsetX, offsetY), color, 0.0f, ALIGN_LEFT, 1.5f, letterSpacing);
}

void TextCache::setColors(unsigned int color, unsigned int extraColor)
{
	const unsigned int convertedColor = Renderer::convertColor(color);
	const unsigned int convertedExtraColor = Renderer::convertColor(extraColor);

	for (auto it = vertexLists.begin(); it != vertexLists.end(); it++)
	{
		for (auto it2 = it->verts.begin(); it2 != it->verts.end(); it2++)
		{
			if (!renderingGlow && it2->saturation == 0)
				it2->col = convertedExtraColor;
			else
				it2->col = convertedColor;
		}
	}

	if (renderingGlow)
		return;

	unsigned int substitColor = Renderer::convertColor(0xFFFFFF00u | (color & 0xFFu));

	for (TextImageSubstitute& it : imageSubstitutes)
		for (int i = 0; i < 4; i++)
			it.vertex[i].col = substitColor;
}

void TextCache::setColor(unsigned int color)
{
	const unsigned int convertedColor = Renderer::convertColor(color);

	for (auto it = vertexLists.begin(); it != vertexLists.end(); it++)
		for (auto it2 = it->verts.begin(); it2 != it->verts.end(); it2++)
			it2->col = convertedColor;

	if (renderingGlow)
		return;

	unsigned int substitColor = Renderer::convertColor(0xFFFFFF00u | (color & 0xFFu));

	for (TextImageSubstitute& it : imageSubstitutes)
		for (int i = 0; i < 4; i++)
			it.vertex[i].col = substitColor;
}

void Font::OnThemeChanged()
{
	static std::map<unsigned int, std::string> defaultMap = {
		{ 0xF300, ":/flags/au.png" },
		{ 0xF301, ":/flags/br.png" },
		{ 0xF302, ":/flags/ca.png" },
		{ 0xF303, ":/flags/cn.png" },
		{ 0xF304, ":/flags/de.png" },
		{ 0xF305, ":/flags/es.png" },
		{ 0xF306, ":/flags/eu.png" },
		{ 0xF307, ":/flags/fr.png" },
		{ 0xF308, ":/flags/gr.png" },
		{ 0xF309, ":/flags/in.png" },
		{ 0xF30A, ":/flags/it.png" },
		{ 0xF30B, ":/flags/jp.png" },
		{ 0xF30C, ":/flags/kr.png" },
		{ 0xF30D, ":/flags/nl.png" },
		{ 0xF30E, ":/flags/no.png" },
		{ 0xF30F, ":/flags/pt.png" },
		{ 0xF310, ":/flags/ru.png" },
		{ 0xF311, ":/flags/sw.png" },
		{ 0xF312, ":/flags/uk.png" },
		{ 0xF313, ":/flags/us.png" },
		{ 0xF314, ":/flags/wr.png" }
	};

	substituableChars = defaultMap;

	auto paths = ResourceManager::getInstance()->getResourcePaths();
	std::reverse(paths.begin(), paths.end());

	for (const auto& testPath : paths)
	{
		auto fontoverrides = Utils::FileSystem::combine(testPath, "fontoverrides");
		for (const auto& file : Utils::FileSystem::getDirectoryFiles(fontoverrides))
		{
			if (file.directory || file.hidden)
				continue;

			if (Utils::String::toLower(Utils::FileSystem::getExtension(file.path)) != ".png")
				continue;

			auto stem = Utils::FileSystem::getStem(file.path);

			auto val = Utils::String::fromHexString(stem);
			if (val >= 0xF000)
			{
				substituableChars.erase(val);
				substituableChars.insert(std::pair<unsigned int, std::string>(val, file.path));
			}
		}
	}
}

}   // namespace OldFont
