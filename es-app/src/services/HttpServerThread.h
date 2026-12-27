#pragma once
#ifndef ES_APP_SERVICES_HTTP_SERVER_THREAD_H
#define ES_APP_SERVICES_HTTP_SERVER_THREAD_H

#include <memory>

class Window;
struct EsWebServer;

// The web server of ES, on the port 1234 until it is destroyed. The connections, the addresses, the access and the file
// manager are in Rust (rust/es-utils/src/web_*.rs): here is what needs the systems, the games and the screen.
class HttpServerThread
{
public:
  explicit HttpServerThread(Window* window);

private:
  struct Stop
  {
	  void operator()(EsWebServer* server) const;
  };

  std::unique_ptr<EsWebServer, Stop> mServer;   // null if the port is taken
};

#endif   // ES_APP_SERVICES_HTTP_SERVER_THREAD_H
