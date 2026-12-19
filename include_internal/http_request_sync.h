#ifndef LIBNETCLIENT_INTERNAL_HTTP_REQUEST_SYNC_H_
#define LIBNETCLIENT_INTERNAL_HTTP_REQUEST_SYNC_H_

#include <curl/curl.h>

#include <map>
#include <string>

namespace simple_http_client {

// Internal sync-over-async helper. Requests are owned by the process-wide
// HTTP transport; waiting uses a shared operation state so a timeout can
// return without leaving a callback dangling.
class HttpRequestSync {
public:
    struct Response {
        int status_code = 0;
        std::string body;
        std::map<std::string, std::string> headers;
        std::string error_message;
        bool completed = false;
        CURLcode curl_code = CURL_LAST;
    };

    HttpRequestSync() = default;
    ~HttpRequestSync() = default;

    Response Execute(const std::string& url,
                      const std::map<std::string, std::string>* headers = nullptr,
                      const std::map<std::string, std::string>* params = nullptr,
                      bool is_post = false,
                      const std::string* save_path = nullptr);
};

} // namespace simple_http_client

#endif // LIBNETCLIENT_INTERNAL_HTTP_REQUEST_SYNC_H_
