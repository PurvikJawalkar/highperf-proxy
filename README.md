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



