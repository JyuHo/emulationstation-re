#pragma once
#ifndef ES_APP_SERVICES_WEB_ANSWER_H
#define ES_APP_SERVICES_WEB_ANSWER_H

#include "es_rust_web.h"

#include <string>

// What a page of the web server answers. Without anything, the answer is empty and says that all went well.
class WebAnswer
{
  public:
	explicit WebAnswer(EsWebAnswer* answer);

	void json(const std::string& content, uint16_t status = 200);
	void html(uint16_t status, const std::string& content);
	void text(uint16_t status, const std::string& content);

	// A file of the disk or of the resources. False if it cannot be read.
	bool file(const std::string& path);

  private:
	EsWebAnswer* mAnswer;
};

#endif   // ES_APP_SERVICES_WEB_ANSWER_H
