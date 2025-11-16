// src/simple_http_proxy.cpp
// Simple HTTP proxy using Poco (HTTP only, no CONNECT).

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

using namespace Poco::Net;
using namespace Poco;
using namespace std;

class ForwardingHandler: public HTTPRequestHandler {
public:
    void handleRequest(HTTPServerRequest& req, HTTPServerResponse& resp) override {
        try {
            // Reject CONNECT here because this is HTTP-only
            if (req.getMethod() == "CONNECT") {
                resp.setStatus(HTTPResponse::HTTP_NOT_IMPLEMENTED);
                resp.send() << "CONNECT not supported in HTTP-only mode.\n";
                return;
            }

            // Build target URI
            URI uri;
            std::string target = req.getURI();
            if (target.find("http://") == 0 || target.find("https://") == 0) {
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

            std::string server = uri.getHost();
            UInt16 port = uri.getPort();
            if (port == 0) port = 80;

            HTTPClientSession session(server, port);
            std::string path = uri.getPathAndQuery();
            if (path.empty()) path = "/";

            HTTPRequest forwardReq(req.getMethod(), path, req.getVersion());
            for (auto it = req.begin(); it != req.end(); ++it) {
                std::string name = it->first;
                if (name == "Proxy-Connection") continue;
                forwardReq.set(name, it->second);
            }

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

            HTTPResponse backendResp;
            std::istream& is = session.receiveResponse(backendResp);

            resp.setStatus(backendResp.getStatus());
            resp.setReason(backendResp.getReason());
            for (auto it = backendResp.begin(); it != backendResp.end(); ++it) {
                const std::string name = it->first;
                if (name == "Transfer-Encoding" || name == "Connection") continue;
                resp.set(name, it->second);
            }

            StreamCopier::copyStream(is, resp.send());
        } catch (const std::exception& ex) {
            resp.setStatus(HTTPResponse::HTTP_INTERNAL_SERVER_ERROR);
            resp.send() << "Proxy error: " << ex.what() << "\n";
        }
    }
};

class ForwardingFactory: public HTTPRequestHandlerFactory {
public:
    HTTPRequestHandler* createRequestHandler(const HTTPServerRequest&) override {
        return new ForwardingHandler;
    }
};

int main(int argc, char** argv) {
    try {
        UInt16 port = 8081; // default port for this separate proxy binary
        if (argc > 1) port = static_cast<UInt16>(std::stoi(argv[1]));

        ServerSocket svs(port);
        HTTPServerParams* pParams = new HTTPServerParams;
        pParams->setMaxQueued(100);
        pParams->setMaxThreads(16);

        HTTPServer server(new ForwardingFactory, svs, pParams);
        server.start();

        std::cout << "Simple HTTP proxy running on port " << port << "\n";
        std::cout << "To stop, press Ctrl+C.\n";

        while (true) Thread::sleep(1000);

        server.stop();
    } catch (const std::exception& ex) {
        std::cerr << "Fatal error: " << ex.what() << std::endl;
        return 1;
    }
    return 0;
}
