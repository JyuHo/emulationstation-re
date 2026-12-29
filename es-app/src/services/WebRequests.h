#pragma once
#ifndef ES_APP_SERVICES_WEB_REQUESTS_H
#define ES_APP_SERVICES_WEB_REQUESTS_H

#include "es_rust_downloads.h"

// The requests and the log of ES, for the downloads that Rust does. Each one waits for its answer: not for the thread of
// the interface.
EsWeb webRequests();

#endif   // ES_APP_SERVICES_WEB_REQUESTS_H
