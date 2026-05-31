//
// libnetclient Main Header
//
// This header includes all public APIs for libnetclient.
// Include this file for access to the HTTP client library.

#ifndef LIBNETCLIENT_H_
#define LIBNETCLIENT_H_

// Simple HTTP Client API - Easy-to-use interface for common HTTP operations
#include "simple_http_client/http_response.h"
#include "simple_http_client/simple_http_client.h"

// Core HTTP request classes (for advanced usage)
#include "simple_http_client/curl_http_request.h"
#include "simple_http_client/curl_http_request_base.h"

// Session and connection management
#include "simple_http_client/session_manager.h"
#include "simple_http_client/curl_network_session.h"

// Message loop and event handling
#include "simple_http_client/libuv_message_loop.h"

// Utilities
#include "simple_http_client/net_util.h"
#include "simple_http_client/net_errors.h"
#include "simple_http_client/proxy.h"

// Library namespace
namespace libnetclient {
    // Convenience aliases for the simple HTTP client
    using HttpResponse = simple_http_client::HttpResponse;
    using SimpleHttpClient = simple_http_client::SimpleHttpClient;
}

#endif // LIBNETCLIENT_H_
