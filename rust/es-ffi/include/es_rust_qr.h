#pragma once
#ifndef ES_RUST_QR_H
#define ES_RUST_QR_H

// Part of es_rust.h: the QR code component (es-utils/src/qr_code.rs, qr_code_widget.rs).

#include "es_rust_widget.h"

extern "C"
{
	void es_qr_init(EsComponent* component);
	bool es_qr_set_text(EsComponent* component, EsText text);   // false, and no code, when it is empty or too long
}

#endif   // ES_RUST_QR_H
