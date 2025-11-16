# backend_server.py
from http.server import BaseHTTPRequestHandler, HTTPServer
import sys

class H(BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.send_header('Content-type','text/plain')
        self.end_headers()
        # argv[1] is a name we pass when starting the server
        self.wfile.write(f"Hello from backend {sys.argv[1]}\n".encode())

if __name__ == '__main__':
    name = sys.argv[1] if len(sys.argv) > 1 else "backend"
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 9001
    server = HTTPServer(('0.0.0.0', port), H)
    print(f"Backend {name} listening on {port}")
    server.serve_forever()
