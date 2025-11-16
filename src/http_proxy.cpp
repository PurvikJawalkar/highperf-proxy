// src/http_proxy.cpp
// HTTP proxy with simple GET caching (lru_cache.h) and integration with
// a RoundRobin load balancer + per-backend ConnectionPool.
//
// For testing the proxy uses two local backends: localhost:9001 and localhost:9002
// (see initBackends()). If you prefer the proxy to forward to the original
// host from the request URI, remove/adjust the load balancer usage.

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
#include <vector>
#include <string>    // <<-- add this
#include <fstream>   // <<-- add this
#include <cstdlib>   // for std::stoi (optional but safe)

#include "lru_cache.h"          // Day 3 cache
#include "load_balancer.h"      // Day 4 load balancer (Backend, RoundRobinLoadBalancer)
#include "connection_pool.h"    // Day 4 connection pool (acquire takes const Backend&)

using namespace Poco::Net;
using namespace Poco;
using namespace std;

// Global cache: adjust size and TTL as you like
static LRUCache globalCache(200, 60); // 200 entries, 60 seconds default TTL

// Global load balancer and connection pool
static RoundRobinLoadBalancer lb;
static ConnectionPool connPool(8, 100); // max 8 sessions per backend, wait 100ms

// Initialize backends for testing.
// Replace or extend these entries with real backend hosts/ports as needed.
 static void initBackends() {
    std::vector<Backend> b;
    b.emplace_back("127.0.0.1", 9001);
    b.emplace_back("127.0.0.1", 9002);
    b.emplace_back("127.0.0.1", 9003);
    b.emplace_back("127.0.0.1", 9004);
    b.emplace_back("127.0.0.1", 9005);
    b.emplace_back("127.0.0.1", 9006);
    lb.setBackends(b);
}

// Helper to check whether load balancer is configured (non-empty)
static bool lbConfigured() {
    return lb.size() > 0;
}

class ForwardingHandler: public HTTPRequestHandler {
public:
    void handleRequest(HTTPServerRequest& req, HTTPServerResponse& resp) override {
        try {
            // Reject CONNECT here - tunnel_server handles HTTPS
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

            // --- Determine which backend to use ---
            // If lb is configured, use lb.next() to pick a backend.
            // Otherwise, fall back to the original host from the request URI.
            Backend chosenBackend;
            if (lbConfigured()) {
                chosenBackend = lb.next();
            } else {
                // use host from URI
                std::string serverHost = uri.getHost();
                UInt16 serverPort = uri.getPort();
                if (serverPort == 0) serverPort = 80;
                chosenBackend = Backend(serverHost, serverPort);
            }

            // Build path used for the backend request
            std::string path = uri.getPathAndQuery();
            if (path.empty()) path = "/";

            // Build HTTPRequest for backend
            HTTPRequest forwardReq(req.getMethod(), path, req.getVersion());
            for (auto it = req.begin(); it != req.end(); ++it) {
                std::string name = it->first;
                if (name == "Proxy-Connection") continue;
                forwardReq.set(name, it->second);
            }

            // Capture body now (before we consume the request stream)
            std::string capturedBody;
            if (req.getChunkedTransferEncoding() || req.getContentLength() > 0) {
                try {
                    std::ostringstream body;
                    StreamCopier::copyStream(req.stream(), body);
                    capturedBody = body.str();
                    forwardReq.setContentLength(capturedBody.size());
                } catch (...) {
                    capturedBody.clear();
                }
            }

            // DEBUG: show which backend we're contacting
            std::cout << "[DEBUG] Forwarding to backend: " << chosenBackend.host << ":" << chosenBackend.port << std::endl;

            // Acquire pooled session for chosen backend (pass by reference)
            auto ps = connPool.acquire(chosenBackend);
            Poco::Net::HTTPClientSession* session = ps.session.get();

            // Send request to backend and receive response
            try {
                std::ostream& osBackend = session->sendRequest(forwardReq);
                if (!capturedBody.empty()) osBackend << capturedBody;

                HTTPResponse backendResp;
                std::istream& is = session->receiveResponse(backendResp);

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

                // Release pooled session back to pool
                connPool.release(std::move(ps));
                return;
            } catch (const std::exception& exSession) {
                // On any session error, release (which will close/destroy as needed) and rethrow to outer handler:
                try { connPool.release(std::move(ps)); } catch (...) {}
                throw; // let outer catch handle reporting to client
            }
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
        // Initialize backends (for testing)
        initBackends();

        UInt16 port = 8080;
        if (argc > 1) port = static_cast<UInt16>(std::stoi(argv[1]));

        ServerSocket svs(port);
        HTTPServerParams* pParams = new HTTPServerParams;
        pParams->setMaxQueued(100);
        pParams->setMaxThreads(16);

        HTTPServer server(new ForwardingFactory, svs, pParams);
        server.start();

        std::cout << "HTTP proxy (with cache + load balancer + connection pool) running on port " << port << "\n";
        std::cout << "Using backends (round-robin): localhost:9001, localhost:9002\n";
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
