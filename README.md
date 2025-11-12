\# High-Performance Proxy (Poco C++)



\## Summary

This project is a learning-first implementation of a high-performance proxy server using Poco C++ libraries. The proxy will support HTTP and HTTPS, caching, load balancing, and connection pooling.



\## Week Plan (high level)

\- Day 1: Project setup, install Poco, write design doc (done).

\- Day 2: Implement HTTP request forwarding and basic HTTPS support skeleton.

\- Day 3: Implement caching (LRU), cache eviction policies.

\- Day 4: Implement load balancing (round-robin / least connections) and connection pooling.

\- Day 5: Testing, documentation, optimization, and final demo.



\## Day 1 checklist (completed)

\- \[x] Create project folder and initialize Git.

\- \[x] Install Visual C++ Build Tools and CMake.

\- \[x] Install vcpkg and Poco libraries.

\- \[x] Build and run a test program using Poco.

\- \[x] Create `docs/design.md` describing the architecture.



\## How to build (quick)

1\. Install Visual Studio Build Tools, CMake, and vcpkg.

2\. Install Poco with vcpkg: `.\\vcpkg.exe install "poco\[net,netssl]:x64-windows"`

3\. From project root:


---

## 🗓️ Day 2 – Handling HTTP and HTTPS Requests

### 🎯 Summary
On Day 2, I implemented the core functionality of the proxy server — handling both HTTP and HTTPS requests securely and efficiently.  
I added a second program to manage encrypted HTTPS traffic using a CONNECT tunnel.

---

### ⚙️ Work Done
- Created `src/tunnel_server.cpp` to handle HTTPS traffic through tunneling.  
- Updated `CMakeLists.txt` to build two executables:
  - `http_proxy.exe` → handles normal HTTP requests.  
  - `tunnel_server.exe` → handles HTTPS requests using TCP tunneling.  
- Rebuilt the project successfully using CMake and verified both executables were generated.  
- Tested both proxies using `curl` commands and confirmed that:
  - `curl.exe -x http://localhost:8080 http://example.com` works for HTTP.  
  - `curl.exe -x http://localhost:8888 https://www.google.com -v` works for HTTPS.  

---

### 🧠 What I Learnt Today
- The difference between HTTP (plain text) and HTTPS (encrypted).  
- How a **CONNECT** request creates a secure tunnel between the client and the destination server.  
- How to handle multiple executables in one CMake project.  
- How to read and fix build errors (missing header `<sstream>`).  
- How to test proxy functionality using `curl`.  
- Basic Git workflow: adding, committing, and ignoring unwanted folders.  

---

### 🚧 Challenges Faced
1. **HTTPS errors:** Initially, only HTTP worked. HTTPS required implementing a tunnel server.  
2. **Build errors:** Compilation failed due to missing C++ headers and CMake configuration mistakes.  
3. **Git issues:** Accidentally added large folders (`vcpkg` and `build`) — learned to fix it with `.gitignore`.  
4. **Folder locked issue:** Couldn’t delete `build` folder while executables were still running — learned to stop programs before rebuilding.  

---

### ✅ Outcome
By the end of Day 2:
- Both HTTP and HTTPS proxy servers are working.  
- Code compiles cleanly with Poco libraries.  
- The project is properly tracked in Git with a clean `.gitignore`.  

Next, I’ll begin **Day 3: Implementing Caching** to speed up repeated requests.

---
---

## 🗓️ Day 3 – Implementing Caching Mechanisms

### 🎯 Summary
On Day 3, I focused on improving the proxy’s performance by adding a caching system.  
Caching allows the proxy to temporarily store responses for popular requests so that
subsequent users get faster results without repeatedly contacting the original server.

---

### ⚙️ Work Done
- Added a new file `src/lru_cache.h` implementing a simple, thread-safe **LRU (Least Recently Used)** cache.  
- Integrated the cache into `src/http_proxy.cpp`:
  - Caches only **GET** requests that returned **200 OK** responses.  
  - Returns cached responses instantly when available.  
  - Adds an extra header `X-Cache: HIT` or `X-Cache: MISS` for easy testing.  
- Default cache settings:
  - Maximum of **200 entries**
  - **TTL = 60 seconds** (each cached page expires after one minute)
- Rebuilt and tested the updated proxy successfully.

---

### 🧠 What I Learnt
- How caching reduces network load and improves response speed.  
- What **TTL (Time-To-Live)** means and how it controls cache expiry.  
- How to design an LRU cache using C++ STL containers and mutexes.  
- How to integrate caching logic safely into an existing proxy workflow.  
- How to test cache behavior using `curl` and read custom headers.

---

### 🧪 Testing
Used PowerShell and `curl` commands:
```powershell
# First request – MISS
curl.exe -i -x http://localhost:8080 http://example.com

# Second request – HIT (served from cache)
curl.exe -i -x http://localhost:8080 http://example.com

# Optional: measure time
curl.exe -x http://localhost:8080 http://example.com -o NUL -w "time_total=%{time_total}\n"

Challenges Faced

Understanding how TTL works and balancing between freshness vs speed.

Ensuring multiple threads don’t access the cache simultaneously (solved using std::mutex).

Avoiding caching for non-GET or error responses.

Verifying cache expiry after TTL = 60 seconds.







