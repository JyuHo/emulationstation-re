#pragma once
#ifndef ES_APP_SERVICES_HTTP_SERVER_THREAD_INTERNAL_H
#define ES_APP_SERVICES_HTTP_SERVER_THREAD_INTERNAL_H

#include "services/WebAnswer.h"

#include <string>

class Window;

struct WebRequest
{
	EsWebPage page;
	std::string system;
	std::string game;
	std::string media;
	std::string body;
	std::string contentType;
	bool wantsPaths;   // the medias by their place on the disk
};

// Each file answers the pages of one area, and gives false for the others. Every page is asked by a thread of the
// server: what touches the screen is posted to the main one.
bool answerSystemPage(const WebRequest& request, WebAnswer& answer, Window* window);
bool answerGamePage(const WebRequest& request, WebAnswer& answer, Window* window);
bool answerActionPage(const WebRequest& request, WebAnswer& answer, Window* window);
bool answerGamelistPage(const WebRequest& request, WebAnswer& answer, Window* window);

#endif   // ES_APP_SERVICES_HTTP_SERVER_THREAD_INTERNAL_H
