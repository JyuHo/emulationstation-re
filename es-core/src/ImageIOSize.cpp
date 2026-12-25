#include "ImageIO.h"

#include "es_rust.h"

// The size of a picture that keeps its shape in a place (es-utils/src/pictures.rs)
Vector2f ImageIO::adjustPictureSizeF(Vector2f imageSize, Vector2f maxSize, bool externSize)
{
	const EsArea size = es_picture_fit({ imageSize.x(), imageSize.y() }, { maxSize.x(), maxSize.y(), externSize });
	return Vector2f(size.width, size.height);
}

Vector2f ImageIO::adjustPictureSizeF(float cxDIB, float cyDIB, float iMaxX, float iMaxY, bool externSize)
{
	return adjustPictureSizeF(Vector2f(cxDIB, cyDIB), Vector2f(iMaxX, iMaxY), externSize);
}

Vector2i ImageIO::adjustPictureSize(Vector2i imageSize, Vector2i maxSize, bool externSize)
{
	const EsPixels size = es_picture_fit_pixels({ imageSize.x(), imageSize.y() }, { maxSize.x(), maxSize.y() }, externSize);
	return Vector2i(size.width, size.height);
}

Vector2i ImageIO::getDecodedSize(Vector2i imageSize, const MaxSizeInfo* maxSize, Vector2i screenSize)
{
	if (maxSize == nullptr)
		return imageSize;

	const EsPixels size = es_picture_kept_size({ imageSize.x(), imageSize.y() }, { maxSize->x(), maxSize->y(), maxSize->externalZoom() }, { screenSize.x(), screenSize.y() });
	return Vector2i(size.width, size.height);
}
