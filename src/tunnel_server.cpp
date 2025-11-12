// src/tunnel_server.cpp
// Simple standalone CONNECT tunnel server: listens on a port and handles CONNECT requests.
// It accepts raw TCP connections, parses initial HTTP request (headers), handles CONNECT,
// and then pipes bytes both ways.

#include <Poco/Net/ServerSocket.h>
#include <Poco/Net/StreamSocket.h>
#include <Poco/Net/SocketAddress.h>
#include <Poco/Thread.h>

#include <vector>
#include <thread>
#include <string>
#include <iostream>
#include <sstream>   // <<--- ADDED: needed for istringstream
#include <stdexcept>

using namespace Poco::Net;
using namespace std;

void socketCopyLoop(StreamSocket& src, StreamSocket& dst) {
    const int BUF = 8192;
    std::vector<char> buf(BUF);
    try {
        while (true) {
            int n = src.receiveBytes(buf.data(), BUF);
            if (n <= 0) break;
            int sent = 0;
            while (sent < n) {
                int s = dst.sendBytes(buf.data()+sent, n - sent);
                if (s <= 0) throw std::runtime_error("sendBytes <=0");
                sent += s;
            }
        }
    } catch (...) {}
}

void handleClient(StreamSocket client) {
    try {
        // Read initial request line + headers (simple read until double CRLF)
        std::string req;
        std::vector<char> buffer(1);
        while (true) {
            int n = client.receiveBytes(buffer.data(), 1);
            if (n <= 0) return;
            req.push_back(buffer[0]);
            size_t L = req.size();
            if (L >= 4 && req.substr(L-4) == "\r\n\r\n") break;
            if (req.size() > 8192) break; // safety
        }

        // Parse first line
        std::istringstream iss(req);
        std::string method, target, version;
        iss >> method >> target >> version;
        if (method != "CONNECT") {
            // Not CONNECT: reply 405 and close
            std::string resp = "HTTP/1.1 405 Method Not Allowed\r\nContent-Length:0\r\n\r\n";
            client.sendBytes(resp.data(), (int)resp.size());
            return;
        }

        // target is host:port
        std::string host_part = target;
        std::string port_str = "443";
        size_t colon = host_part.find(':');
        if (colon != std::string::npos) {
            port_str = host_part.substr(colon+1);
            host_part = host_part.substr(0, colon);
        }
        unsigned short port = static_cast<unsigned short>(std::stoi(port_str));

        // Connect to backend
        StreamSocket backend;
        backend.connect(SocketAddress(host_part, port));

        // Send 200 Connection Established to client
        std::string established = "HTTP/1.1 200 Connection Established\r\n\r\n";
        client.sendBytes(established.data(), (int)established.size());

        // Pipe bytes both ways
        std::thread t1(socketCopyLoop, std::ref(client), std::ref(backend));
        std::thread t2(socketCopyLoop, std::ref(backend), std::ref(client));
        t1.join();
        t2.join();
    } catch (const std::exception& ex) {
        try {
            std::string msgBody = ex.what();
            std::string resp = std::string("HTTP/1.1 502 Bad Gateway\r\nContent-Length: ") 
                                 + std::to_string(msgBody.size()) + "\r\n\r\n" + msgBody;
            client.sendBytes(resp.data(), (int)resp.size());
        } catch (...) {}
    }
}

int main(int argc, char** argv) {
    try {
        unsigned short port = 8888;
        if (argc > 1) port = static_cast<unsigned short>(std::stoi(argv[1]));
        ServerSocket serverSocket(port);
        std::cout << "Standalone tunnel server listening on port " << port << "\n";
        while (true) {
            StreamSocket client = serverSocket.acceptConnection();
            std::thread t(handleClient, std::move(client));
            t.detach();
        }
    } catch (const std::exception& ex) {
        std::cerr << "Fatal: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}
