// src/http_proxy.cpp
// HTTP proxy with simple GET caching using the LRUCache (lru_cache.h).
// Educational example: caches only GET responses with 200 OK and adds X-Cache header.

#include <Poco/Net/HTTPServer.h>
#include <Poco/Net/HTTPRequestHandler.h>
#include <Poco/Net/HTTPRequestHandlerFactory.h>
#include <Poco/Net/HTTPServerParams.h>
#include <Poco/Net/HTTPClientSession.h>
#include <Poco/Net/HTTPResponse.h>
#include <Poco/Net/HTTPServerRequest.h>
#include <Poco/Net/HTTPServerResponse.h>
#include <Poco/URI.h>
#include <Poco/StreamCopier.h>
#include <Poco/Net/ServerSocket.h>
#include <Poco/Thread.h>

#include <iostream>
#include <sstream>
#include <memory>

#include "lru_cache.h" // make sure this file exists (from Day 3 instructions)

using namespace Poco::Net;
using namespace Poco;
using namespace std;

// Global cache: adjust size and TTL as you like
static LRUCache globalCache(200, 60); // 200 entries, 60 seconds default TTL

class ForwardingHandler: public HTTPRequestHandler {
public:
    void handleRequest(HTTPServerRequest& req, HTTPServerResponse& resp) override {
        try {
            // Reject CONNECT here - tunnel server handles HTTPS
            if (req.getMethod() == "CONNECT") {
                resp.setStatus(HTTPResponse::HTTP_NOT_IMPLEMENTED);
                resp.send() << "CONNECT not supported by http_proxy. Use tunnel_server for HTTPS.\n";
                return;
            }

            // Build target URI from requested absolute URI or Host header
            URI uri;
            std::string target = req.getURI();
            if (target.rfind("http://", 0) == 0 || target.rfind("https://", 0) == 0) {
                uri = URI(target);
            } else {
                std::string host = req.get("Host", "");
                if (host.empty()) {
                    resp.setStatus(HTTPResponse::HTTP_BAD_REQUEST);
                    resp.send() << "Missing Host header\n";
                    return;
                }
                std::ostringstream oss;
                oss << "http://" << host << target;
                uri = URI(oss.str());
            }

            // Compose cache key (absolute URL)
            std::string cacheKey = uri.toString();

            // Only cache GET requests
            if (req.getMethod() == "GET") {
                auto cached = globalCache.get(cacheKey);
                if (cached) {
                    // Return cached response
                    resp.setStatus(static_cast<HTTPResponse::HTTPStatus>(cached->status));
                    resp.setReason(cached->reason);
                    for (const auto &h : cached->headers) {
                        resp.set(h.first, h.second);
                    }
                    resp.set("X-Cache", "HIT");
                    std::ostream& os = resp.send();
                    os << cached->body;
                    return;
                }
            }

            // Prepare backend target
            std::string server = uri.getHost();
            UInt16 port = uri.getPort();
            if (port == 0) port = 80;

            HTTPClientSession session(server, port);
            std::string path = uri.getPathAndQuery();
            if (path.empty()) path = "/";

            // Build request to backend
            HTTPRequest forwardReq(req.getMethod(), path, req.getVersion());
            for (auto it = req.begin(); it != req.end(); ++it) {
                std::string name = it->first;
                if (name == "Proxy-Connection") continue;
                forwardReq.set(name, it->second);
            }

            // Forward request body if present (POST, etc.)
            if (req.getChunkedTransferEncoding() || req.getContentLength() > 0) {
                std::ostringstream body;
                StreamCopier::copyStream(req.stream(), body);
                std::string b = body.str();
                forwardReq.setContentLength(b.size());
                std::ostream& os = session.sendRequest(forwardReq);
                os << b;
            } else {
                session.sendRequest(forwardReq);
            }

            // Receive response from backend
            HTTPResponse backendResp;
            std::istream& is = session.receiveResponse(backendResp);

            // Collect response body into string (so we can cache it)
            std::ostringstream respBodyStream;
            StreamCopier::copyStream(is, respBodyStream);
            std::string respBody = respBodyStream.str();

            // Set response status and headers for client
            resp.setStatus(backendResp.getStatus());
            resp.setReason(backendResp.getReason());
            for (auto it = backendResp.begin(); it != backendResp.end(); ++it) {
                const std::string name = it->first;
                if (name == "Transfer-Encoding" || name == "Connection") continue;
                resp.set(name, it->second);
            }

            // Add X-Cache header (MISS)
            resp.set("X-Cache", "MISS");

            // Cache the response if it's a GET and 200 OK (basic safety)
            if (req.getMethod() == "GET" && backendResp.getStatus() == HTTPResponse::HTTP_OK) {
                auto cachedResp = std::make_shared<CachedResponse>();
                cachedResp->status = backendResp.getStatus();
                cachedResp->reason = backendResp.getReason();
                cachedResp->headers.clear();
                for (auto it = backendResp.begin(); it != backendResp.end(); ++it) {
                    cachedResp->headers[it->first] = it->second;
                }
                cachedResp->body = respBody;
                // Put into cache (uses default TTL configured in globalCache)
                globalCache.put(cacheKey, cachedResp);
            }

            // Send body to client
            std::ostream& osClient = resp.send();
            osClient << respBody;
        } catch (const std::exception& ex) {
            resp.setStatus(HTTPResponse::HTTP_INTERNAL_SERVER_ERROR);
            resp.send() << "Proxy error: " << ex.what() << "\n";
        }
    }
};

class ForwardingFactory: public HTTPRequestHandlerFactory {
public:
    HTTPRequestHandler* createRequestHandler(const HTTPServerRequest& request) override {
        return new ForwardingHandler;
    }
};

int main(int argc, char** argv) {
    try {
        UInt16 port = 8080;
        if (argc > 1) port = static_cast<UInt16>(std::stoi(argv[1]));

        ServerSocket svs(port);
        HTTPServerParams* pParams = new HTTPServerParams;
        pParams->setMaxQueued(100);
        pParams->setMaxThreads(16);

        HTTPServer server(new ForwardingFactory, svs, pParams);
        server.start();

        std::cout << "HTTP proxy (with cache) running on port " << port << "\n";
        std::cout << "To stop, press Ctrl+C in this console.\n";

        while (true) {
            Thread::sleep(1000);
        }

        server.stop();
    } catch (const std::exception& ex) {
        std::cerr << "Fatal error: " << ex.what() << std::endl;
        return 1;
    }
    return 0;
}
