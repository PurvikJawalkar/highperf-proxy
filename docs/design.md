\# Design: High-Performance Proxy Server (plain English)



\## Goal

Build a proxy server in C++ (using Poco libraries) that sits between users' browsers and backend web servers. It should:

\- Accept HTTP and HTTPS requests from clients (browsers).

\- Forward requests to backend servers and return responses to clients.

\- Cache frequently requested responses to serve them faster.

\- Distribute incoming requests among several backend servers (load balancing).

\- Keep connections open to backends for speed (connection pooling).

\- Log actions and be configurable (ports, backend list, cache size).



\## Who uses it

\- A user’s browser configured to use the proxy.

\- Scripts or tools that send HTTP(S) requests via the proxy.



\## Main components (simple explanation)

1\. \*\*Listener\*\*  

&nbsp;  - Waits for incoming connections from browsers on a port (example: 8080).

2\. \*\*Request Handler\*\*  

&nbsp;  - Reads the incoming HTTP(S) request.

&nbsp;  - Checks cache. If cached and valid → return cached response.

&nbsp;  - If not cached → asks Load Balancer for a backend, sends request to backend, receives response, stores it in cache (if cacheable), and returns it to client.

3\. \*\*Cache Manager\*\*  

&nbsp;  - Stores responses (like HTML, images) using keys (e.g., URL + headers).

&nbsp;  - Has a limit (max size or item count) and an eviction policy (LRU - least recently used).

4\. \*\*Load Balancer\*\*  

&nbsp;  - Chooses which backend server to use (simple algorithm: round-robin or least-connections).

5\. \*\*Connection Pool\*\*  

&nbsp;  - Keeps a set of open connections to backends so the proxy does not open/close TCP connections for every request.

6\. \*\*SSL/TLS Layer\*\*  

&nbsp;  - For HTTPS, the proxy handles SSL/TLS connections securely to forward traffic to backend servers (using Poco's SSL tools).

7\. \*\*Logger and Config\*\*  

&nbsp;  - Logs requests/responses and errors.

&nbsp;  - Configuration file lists listening port, backend servers, cache settings.



\## Simple data flow (one paragraph)

Browser → Listener → Request Handler  

Request Handler: check Cache → if hit: return cached response.  

If miss: Load Balancer picks a backend → Connection Pool provides a connection → backend returns response → Cache Manager stores response (if allowed) → Request Handler sends response back to Browser.



\## Simple deployment idea for testing

\- Run the proxy on your local machine.

\- Use 2 simple backend web servers (can be local small HTTP servers) to test load balancing.

\- Use a browser or `curl` to send requests to the proxy.

\- Observe logs to verify caching and load balancing behavior.



\## Day 1 goal (what is finished)

\- Project folder created and git initialized.

\- Build tools and Poco installed and tested.

\- Basic project skeleton and this design document created.



\## Notes for Day 2

\- Start by implementing the Listener and a very simple Request Handler that forwards plain HTTP requests (no caching or HTTPS yet).

\- Use Poco Net classes (HTTPClientSession, HTTPRequest, HTTPResponse) to forward requests.



