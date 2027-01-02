#pragma once
#ifndef ES_APP_META_DATA_INTERNAL_H
#define ES_APP_META_DATA_INTERNAL_H

#include "es_rust.h"

// What the files MetaData*.cpp share to call Rust
namespace MetaDataDetail
{
	// The disk, the home folder and the time zone. It must not be kept
	EsMetadataHost host();
}   // namespace MetaDataDetail

#endif   // ES_APP_META_DATA_INTERNAL_H
