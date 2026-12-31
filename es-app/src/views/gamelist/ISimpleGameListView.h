#pragma once
#ifndef ES_APP_VIEWS_GAME_LIST_ISIMPLE_GAME_LIST_VIEW_H
#define ES_APP_VIEWS_GAME_LIST_ISIMPLE_GAME_LIST_VIEW_H

#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "views/gamelist/IGameListView.h"
#include "views/gamelist/ListPopup.h"
#include <stack>
#include <set>
#include "MultiStateInput.h"
#include "watchers/WatchersManager.h"
#include "es_rust_game_list.h"
#include "es_rust_ui_views.h"

#include <atomic>

class ISimpleGameListView : public IGameListView, public IWatcherNotify
{
public:
	ISimpleGameListView(Window* window, FolderData* root, bool temporary = false);
	~ISimpleGameListView() override;

	// Called when a new file is added, a file is removed, a file's metadata changes, or a file's children are sorted.
	// NOTE: FILE_SORTED is only reported for the topmost FileData, where the sort started.
	//       Since sorts are recursive, that FileData's children probably changed too.
	void onFileChanged(FileData* file, FileChangeType change) override;
	
	// Called whenever the theme changes.
	void onThemeChanged(const std::shared_ptr<ThemeData>& theme) override;

	FileData* getCursor() override = 0;
	void setCursor(FileData*) override = 0;
	virtual int getCursorIndex() =0; 
	virtual void setCursorIndex(int index) =0; 

	virtual void resetLastCursor() = 0;

	void update(int deltaTime) override;
	void OnWatcherChanged(IWatcher* component) override;
	bool input(InputConfig* config, Input input) override;
	void launch(FileData* game) override = 0;
	
	std::vector<std::string> getEntriesLetters() override;
	// virtual std::vector<FileData*> getFileDataEntries() = 0;

	void moveToFolder(FolderData* folder);

	void repopulate() override;

	void setPopupContext(std::shared_ptr<IGameListView> pThis, std::shared_ptr<GuiComponent> parentView, const std::string label, const std::function<void()>& onExitTemporary);
	void closePopupContext();
	
	virtual void moveToRandomGame();
	virtual bool moveToLetter(const std::string& letter);
	virtual void moveToLetterByOffset(int offset);
	virtual void moveToNextLetter();
	virtual void moveToPreviousLetter();

	void showQuickSearch();
	void launchSelectedGame();
	void showSelectedGameOptions();
	void showGamelistOptions();
	void showSelectedGameSaveSnapshots();
	void toggleFavoritesFilter();

	std::vector<HelpPrompt> getHelpPrompts() override;
	bool onAction(const std::string& action) override;

	const std::vector<GuiComponent*>& getThemeExtras() const { return mThemeExtras; }

protected:	
	FolderData* createParentFolderData();
	FileData*   createNoEntriesPlaceholder();
	FileData*   mLastParentFolderData;

	void	  updateThemeExtrasBindings();

	void	  updateFolderPath();
	void      updateHeaderLogoAndText();
	void	  goBack();

	virtual std::string getQuickSystemSelectRightButton() = 0;
	virtual std::string getQuickSystemSelectLeftButton() = 0;
	static std::string quickSystemSelectButton(EsQuickButton button);
	virtual void populateList(const std::vector<FileData*>& files) = 0;
	
	bool cursorHasSaveStatesEnabled();

	// Rust chooses what a button, a theme or the help bar does (rust/es-utils/src/list_actions.rs)
	EsGameListState actionState();
	bool run(EsGameListAction action);   // false when it is not for this list
	bool runOnList(EsGameListAction action);
	void launchSelectedVersion(FileData* cursor);

	TextComponent mHeaderText;
	ImageComponent mHeaderImage;
	ImageComponent mBackground;
	TextComponent mFolderPath;

	ListPopup mPopup;

	std::vector<GuiComponent*> mThemeExtras;
	std::atomic<bool> mNetworkBindingsDirty{ false };   // set by the watcher thread

	std::stack<FileData*> mCursorStack;

	MultiStateInput mOKButton;
	MultiStateInput mXButton;
	MultiStateInput mYButton;
	MultiStateInput mSelectButton;

	ThemeData::ExtraImportType mExtraMode;	
};

#endif // ES_APP_VIEWS_GAME_LIST_ISIMPLE_GAME_LIST_VIEW_H
