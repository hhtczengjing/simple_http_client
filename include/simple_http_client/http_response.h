//
// HTTP Response Wrapper Class
// Phase 4 of libnetclient migration
//
// This class wraps HTTP responses with status code, headers, body, and error info

#ifndef LIBNETCLIENT_HTTP_RESPONSE_H_
#define LIBNETCLIENT_HTTP_RESPONSE_H_

#include <string>
#include <map>
#include <sstream>

namespace simple_http_client {

struct HttpResponse {
    int status_code = 0;
    std::string body;
    std::map<std::string, std::string> headers;
    std::string error_message;

    // Check if the response status indicates success (2xx)
    bool IsSuccess() const {
        return status_code >= 200 && status_code < 300;
    }

    // Documentation-compatible aliases.
    bool IsSuccessful() const { return IsSuccess(); }
    int GetStatusCode() const { return status_code; }
    const std::string& GetBody() const { return body; }
    const std::string& GetError() const { return error_message; }
    const std::map<std::string, std::string>& GetHeaders() const {
        return headers;
    }

    // Check if an error occurred
    bool HasError() const {
        return !error_message.empty();
    }

    // Convert response to string representation
    std::string ToString() const {
        std::ostringstream oss;
        oss << "HttpResponse {\n";
        oss << "  status_code: " << status_code << "\n";
        oss << "  body_size: " << body.size() << " bytes\n";
        oss << "  headers: " << headers.size() << " items\n";

        if (!error_message.empty()) {
            oss << "  error_message: " << error_message << "\n";
        }

        oss << "}";
        return oss.str();
    }
};

} // namespace simple_http_client

#endif // LIBNETCLIENT_HTTP_RESPONSE_H_
