#pragma once
#ifndef ES_CORE_HTTP_REQ_H
#define ES_CORE_HTTP_REQ_H

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct EsHttpRequest;

/* Usage:
 * HttpReq myRequest("www.google.com", "/index.html");
 * //for blocking behavior: while(myRequest.status() == HttpReq::REQ_IN_PROGRESS);
 * //for non-blocking behavior: check if(myRequest.status() != HttpReq::REQ_IN_PROGRESS) in some sort of update method
 * 
 * //once one of those completes, the request is ready
 * if(myRequest.status() != REQ_SUCCESS)
 * {
 *    //an error occurred
 *    LOG(LogError) << "HTTP request error - " << myRequest.getErrorMessage();
 *    return;
 * }
 *
 * std::string content = myRequest.getContent();
 * //process contents...
*/

#define HTTP_REQ_USERAGENT "Mozilla/5.0 (Windows NT x.y; Win64; x64; rv:10.0) Gecko/20100101 Firefox/10.0"

class HttpReqOptions
{
public:
  HttpReqOptions() = default;
  HttpReqOptions(const std::string& filename)
	  : outputFilename(filename)
  {
  }

	std::string outputFilename;
	std::vector<std::string> customHeaders;
	// Opt-in: verify the server's TLS certificate (default keeps the historical behaviour: no peer verification)
	bool verifySsl = false;
	// Opt-in: advertise and transparently decode compressed responses (gzip, deflate...)
	bool acceptCompressed = false;
	// Opt-in: HTTP errors that are an expected answer are logged at debug level instead of error
	bool quietErrors = false;
	std::string dataToPost;
	std::string userAgent = HTTP_REQ_USERAGENT;
	long connectTimeout = 10000L;
	bool useCookieManager = true;
};

// The requests are in Rust (es-utils/src/http.rs): they all move together, when one of them is asked for its status.
class HttpReq
{
public:
	HttpReq(const std::string& url, HttpReqOptions* options = nullptr);
	HttpReq(const std::string& url, const std::string& outputFilename);

	enum Status
	{
		REQ_IN_PROGRESS = 0,
		REQ_IO_ERROR	= 3,				
		REQ_FILESTREAM_ERROR = 4,		

		REQ_SUCCESS = 200,
		REQ_400_BADREQUEST = 400,
		REQ_401_FORBIDDEN = 401,
		REQ_403_BADLOGIN = 403,
		REQ_404_NOTFOUND = 404,
		
		REQ_426_SERVERMAINTENANCE = 423,
		REQ_426_BLACKLISTED = 426,
		REQ_429_TOOMANYREQUESTS = 429,

		REQ_430_TOOMANYSCRAPS = 430,
		REQ_430_TOOMANYFAILURES = 431,
		REQ_500_INTERNALSERVERERROR = 500
	};

	Status status();   // process any received data and return the status afterwards

	std::string getErrorMsg();

	std::string getContent();   // mStatus must be REQ_SUCCESS

	static std::string urlEncode(const std::string& s);

	int getPercent();
	int64_t getPosition();

	std::string getUrl()
	{
		return mUrl;
	}
	std::string getResponseHeader(const std::string& header);

	bool wait();

	static std::string cookies();   // their file, in a folder that is created if needed
	static void resetCookies();

private:
  struct Close
  {
	  void operator()(EsHttpRequest* request) const;
  };

  std::string mUrl;
  std::unique_ptr<EsHttpRequest, Close> mRequest;
};

#endif // ES_CORE_HTTP_REQ_H
