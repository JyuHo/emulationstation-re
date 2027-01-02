#pragma once
#ifndef ES_APP_ROMM_ROMM_HOST_H
#define ES_APP_ROMM_ROMM_HOST_H

struct EsRommHost;

namespace Romm
{
	// What the Rust code of RomM needs from the rest of ES
	const EsRommHost* host();
}   // namespace Romm

#endif
