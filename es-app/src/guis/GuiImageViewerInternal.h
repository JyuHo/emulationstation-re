#pragma once
#ifndef ES_APP_GUIS_GUI_IMAGE_VIEWER_INTERNAL_H
#define ES_APP_GUIS_GUI_IMAGE_VIEWER_INTERNAL_H

// Whether a viewer is still on screen: the document loaders run in background threads and must
// stop touching the grid once the viewer was closed.
extern bool g_isGuiImageViewerRunning;

#endif   // ES_APP_GUIS_GUI_IMAGE_VIEWER_INTERNAL_H
