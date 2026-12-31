#pragma once
#ifndef ES_APP_VIEWS_CCCSYSTEM_VIEW_H
#define ES_APP_VIEWS_CCCSYSTEM_VIEW_H

#include "es_rust_carousel.h"
#include "es_rust_core_components_b.h"
#include "components/IList.h"
#include "components/TextComponent.h"
#include "resources/Font.h"
#include "GuiComponent.h"
#include <memory>
#include <functional>

class ThemeData;
class IBindable;

struct CarouselComponentData
{
	std::shared_ptr<GuiComponent> logo;
};

enum class CarouselImageSource
{
	TEXT,
	THUMBNAIL,
	IMAGE,
	MARQUEE,
	FANART,
	TITLESHOT,
	BOXART,
	CARTRIDGE,
	BOXBACK,
	MIX
};

enum class CarouselType : unsigned int
{
	HORIZONTAL = 0,
	VERTICAL = 1,
	VERTICAL_WHEEL = 2,
	HORIZONTAL_WHEEL = 3
};


class CarouselItemTemplate : public GuiComponent
{
public:
	CarouselItemTemplate(const std::string& name, Window* window);

	void loadFromString(const std::string& xml, std::map<std::string, std::string>* map = nullptr);
	void loadTemplatedChildren(const ThemeData::ThemeElement* elem);

	bool selectStoryboard(const std::string& name = "") override;
	void deselectStoryboard(bool restoreinitialProperties = true) override;
	void startStoryboard() override;
	bool storyBoardExists(const std::string& name = "", const std::string& propertyName = "") override;

	void playDefaultActivationStoryboard(bool activation);

	void updateBindings(IBindable* bindable) override;

private:
	std::string mName;
};

class CarouselComponent : public IList<CarouselComponentData, IBindable*>
{
public:
	CarouselComponent(Window* window);
	~CarouselComponent() override;

	void setThemedContext(const std::string& logoName, const std::string& logoTextName, const std::string& elementName, const std::string& className, CarouselType type, CarouselImageSource source);

	void setDefaultBackground(unsigned int color, unsigned int colorEnd, bool gradientHorizontal);

	std::string getThemeTypeName() override { return mThemeClass; }

	void onShow() override;
	void onHide() override;

	bool input(InputConfig* config, Input input) override;
	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;

	std::vector<HelpPrompt> getHelpPrompts() override;

	void		add(const std::string& name, IBindable* obj, bool preloadLogo = false);
	IBindable*	getActiveObject();

	inline void setCursorChangedCallback(const std::function<void(CursorState state)>& func) { mCursorChangedCallback = func; }
	void	applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties) override;

	int getLastCursor() { return mLastCursor; }
	void resetLastCursor() { mLastCursor = -1; }

	bool onMouseClick(int button, bool pressed, int x, int y) override;
	void onMouseMove(int x, int y) override;
	bool onMouseWheel(int delta) override;

	std::string getDefaultTransition() { return mDefaultTransition; }
	float getTransitionSpeed() { return mTransitionSpeed; }

	std::shared_ptr<GuiComponent> getLogo(int index);

protected:
	void onCursorChanged(const CursorState& state) override;

private:
	void	 clearEntries();

	int		 moveCursorFast(bool forward = true);

	void onScreenSaverActivate() override;
	void onScreenSaverDeactivate() override;
	void topWindow(bool isTop) override;

	void getCarouselFromTheme(const ThemeData::ThemeElement* elem);

	void startLogoStoryboard(GuiComponent& logo);
	void updateItems();   // tells them to Rust
	void updateSide();
	void updateOffscreenLogos(int deltaTime, int start, int visible);
	void renderLogos(const Transform4x4f& trans);
	void moveToCursor();

	CarouselType getType() const;
	bool isWheel() const;
	bool isVertical() const;
	Vector2f getLogoSize() const;

	void ensureLogo(IList<CarouselComponentData, IBindable*>::Entry& entry);
	void ensureLogos();

	// What the theme asks for. The place of the logos, the moves and the mouse are written in Rust: rust/es-utils/src/carousel_widget.rs
	EsCarouselOptions* mOptions;

	bool mDisable;
	bool mScreensaverActive;

	bool mWasRendered;
	bool mLogoStoryboardsRunning = false;

	std::function<void(CursorState state)> mCursorChangedCallback;

	std::shared_ptr<ThemeData>	mTheme;

	std::string					mThemeViewName;
	std::string					mThemeLogoName;
	std::string					mThemeLogoTextName;
	std::string					mThemeElementName;
	std::string					mThemeClass;

	int mLastCursor;	
	CursorState mLastCursorState;

	CarouselImageSource		mImageSource;

	Vector2f		mLogoRotationOrigin;
	Alignment mLogoAlignment;
	std::string		mDefaultTransition;
	std::string		mScrollSound;
	float mTransitionSpeed;

	bool			mAnyLogoHasScaleStoryboard;
	bool			mAnyLogoHasOpacityStoryboard;

public:
  bool isHorizontalCarousel()
  {
	  return getType() == CarouselType::HORIZONTAL || getType() == CarouselType::HORIZONTAL_WHEEL;
  }
};

#endif // ES_APP_VIEWS_SYSTEM_VIEW_H
