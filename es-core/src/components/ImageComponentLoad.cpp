// What an ImageComponent shows: a picture in memory, or one that is already open. The files are in
// ImageComponentLoadImage.cpp. Rust keeps the texture, and the next one while it is read by a thread.
#include "components/ImageComponent.h"

#include "es_rust_picture.h"
#include "resources/TextureResource.h"

void ImageComponent::setImage(const char* path, size_t length, bool tile)
{
	mPath = "";
	std::shared_ptr<TextureResource> texture;
	if (path != nullptr)
	{
		texture = TextureResource::get("", tile);
		texture->initFromMemory(path, length);
	}
	setImage(texture);
}

void ImageComponent::setImage(const std::shared_ptr<TextureResource>& texture)
{
	es_picture_replace(state(), TextureResource::handle(texture));
	resize();
}

void ImageComponent::updateLayout()
{
	resize();
	updateVertices();
	updateColors();
}

void ImageComponent::watchTextureLoading()
{
	if (es_picture_arrive(state()))
		updateLayout();
}

bool ImageComponent::hasImage() const
{
	return es_picture_has_texture(state());
}

bool ImageComponent::isImageShown() const
{
	const auto texture = getTexture();
	return texture != nullptr && !es_picture_is_waiting(state()) && texture->bind();
}

std::shared_ptr<TextureResource> ImageComponent::getTexture() const
{
	return TextureResource::of(es_picture_texture(state()));
}
