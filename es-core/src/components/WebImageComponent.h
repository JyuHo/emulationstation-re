#pragma once

#include "ImageComponent.h"
#include "BusyComponent.h"

class HttpReq;
struct EsWebImage;

class WebImageComponent : public ImageComponent
{
public:		
	WebImageComponent(Window* window, double keepInCacheDuration = -1);
	~WebImageComponent() override;

	std::string getThemeTypeName() override { return "webimage"; }

	void setImage(const std::string& path, bool tile = false, const MaxSizeInfo& maxSize = MaxSizeInfo::Empty, bool checkFileExists = true, bool allowMultiImagePlaylist = false) override;

	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;

	void setOnImageLoaded(const std::function<void()> onLoaded) { mOnLoaded = onLoaded; }

protected:
	void resize() override;

private:
	HttpReq*	mRequest = nullptr;
	
	MaxSizeInfo mMaxSize;
	
	std::function<void()> mOnLoaded;

	BusyComponent*		  mBusyAnim;

	EsWebImage* mState;
};
