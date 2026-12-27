#pragma once
#ifndef ES_APP_VIEWS_SYSTEM_VIEW_H
#define ES_APP_VIEWS_SYSTEM_VIEW_H

// System view: the carousel of systems shown on the main screen, with its background extras,
// information bar and navigation overlay. Theme changes rebuild the entries; input and mouse
// handling move the camera and activate the selected system.

#include "components/IList.h"
#include "components/TextComponent.h"
#include "resources/Font.h"
#include "GuiComponent.h"
#include "MultiStateInput.h"
#include "watchers/WatchersManager.h"

#include <atomic>

#include "components/CarouselComponent.h"
#include "components/TextListComponent.h"
#include "components/ImageGridComponent.h"

#include <memory>
#include <functional>
#include <map>
#include <unordered_set>

#include "SystemViewControlWrapper.h"
#include "es_rust_systems.h"

class AnimatedImageComponent;
class SystemData;
class VideoVlcComponent;

struct SystemViewData
{
	SystemData* object;
	std::vector<GuiComponent*> backgroundExtras;
};

class SystemView : public GuiComponent, public IWatcherNotify
{
public:
	SystemView(Window* window);
	~SystemView() override;

	void goToSystem(SystemData* system, bool animate);

	void onThemeChanged(const std::shared_ptr<ThemeData>& theme);
	void reloadTheme(SystemData* system);

	SystemData* getActiveSystem();

	// GuiComponent overrides
	void onShow() override;
	void onHide() override;
	void onScreenSaverActivate() override;
	void onScreenSaverDeactivate() override;
	void topWindow(bool isTop) override;

	bool input(InputConfig* config, Input input) override;
	void update(int deltaTime) override;
	void updateVisibleExtras(int deltaTime);
	void OnWatcherChanged(IWatcher* component) override;
	void render(const Transform4x4f& parentTrans) override;

	// Help
	std::vector<HelpPrompt> getHelpPrompts() override;
	HelpStyle getHelpStyle() override;

	// Mouse support
	bool hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult = nullptr) override;
	void onMouseMove(int x, int y) override;
	bool onMouseWheel(int delta) override;
	bool onMouseClick(int button, bool pressed, int x, int y) override;

	bool onAction(const std::string& action) override;

	int getCursorIndex();
	int size();
	SystemData* getSelectedSystem();
	std::vector<SystemData*> getObjects();

protected:
	//virtual void onCursorChanged(const CursorState& state) override;
	void onCursorChanged(const CursorState& state);
	SystemData* getSelected();

private:
	void	 loadExtras(SystemData* system);
	void	 ensureTexture(GuiComponent* extra, TextureLoadMode mode = TextureLoadMode::LOADNOMOVETOTOP);

	void	 updateExtraTextBinding();
	void	 showQuickSearch();

	void	 preloadExtraNeighbours(int cursor);
	void	 setExtraRequired(SystemViewData& data, bool required);

	void	 activateExtras(int cursor, bool activate = true);	
	void	 updateExtras(const std::function<void(GuiComponent*)>& func);
	void	 clearEntries();

	int		 moveCursorFast(bool forward = true);

	void	 showNetplay();
	bool	 showNavigationBar();
	void	 showNavigationBar(const std::string& title, const std::function<std::string(SystemData* system)>& selector);

	void	 populate();
	CarouselComponent* newCarousel();
	void	 getViewElements(const std::shared_ptr<ThemeData>& theme);
	void	 getDefaultElements(void);
	void	 getCarouselFromTheme(const ThemeData::ThemeElement* elem);

	std::vector<int32_t> visibleSystems() const;
	EsSystemsSelection selection();
	void showStage(const EsSystemsUpdate& update);
	void hideOtherExtras();
	std::string informationText();

	EsSystemsScene scene(const Transform4x4f& trans);
	std::vector<EsSystemsStep> steps(const Transform4x4f& trans);
	void renderStep(const EsSystemsStep& step, const Transform4x4f& trans);
	void renderExtra(const EsSystemsStep& step);

	ControlWrapper						mCarousel;

	TextComponent						mSystemInfo;

	std::vector<GuiComponent*>			mStaticBackgrounds;
	std::vector<SystemViewData>			mEntries;

	// The move from a system to another and the information about it, in Rust
	std::unique_ptr<EsSystemStage, decltype(&es_systems_free)> mStage;

	bool mViewNeedsReload;
	std::atomic<bool> mNetworkBindingsDirty{ false };   // set by the watcher thread
	bool			mDisable;
	bool			mScreensaverActive;

	MultiStateInput mYButton;

	float			mSystemInfoDelay;
	bool			mSystemInfoCountOnly;

	std::string		mExtraTransitionType;
	float			mExtraTransitionSpeed;
	bool			mExtraTransitionHorizontal;
};

#endif // ES_APP_VIEWS_SYSTEM_VIEW_H
