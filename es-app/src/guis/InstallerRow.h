#pragma once
#ifndef ES_APP_GUIS_INSTALLER_ROW_H
#define ES_APP_GUIS_INSTALLER_ROW_H

#include "components/ComponentGrid.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "es_rust_installer.h"

#include <string>

// What a row of the pages that install something shows
struct InstallerItem
{
	std::string id;   // of the queue of the downloads
	std::string title;
	std::string sign;
	std::string details;
	std::string picture;   // its address, or empty
	bool isPending = false;
};

// The icon of the state, the title above the details, and a picture on the right
class InstallerRow : public ComponentGrid
{
  public:
	InstallerRow(Window* window, EsInstallKind kind, const InstallerItem& item);

	void setColor(unsigned int color) override;

  private:
	void place(EsInstallKind kind, const InstallerItem& item);
	void addPicture(const std::string& address, int cacheTime, const Vector2f& size);

	std::shared_ptr<TextComponent> mSign;
	std::shared_ptr<TextComponent> mTitle;
	std::shared_ptr<TextComponent> mDetails;
	std::shared_ptr<ImageComponent> mPicture;
	std::shared_ptr<TextComponent> mPlaceholder;   // instead of the logo of a program that has none
};

#endif   // ES_APP_GUIS_INSTALLER_ROW_H
