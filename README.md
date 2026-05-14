# 2025-2026 Spring Operating Systems Course Project

This project implements a multithreaded concurrent system with producer and consumer threads operating over bounded shared buffers. It includes synchronization mechanisms (Mutex & Semaphore) and an advanced deadlock detection system utilizing a resource allocation graph.

## Directory Structure
- `Makefile`: Compilation script
- `README.md`: This file
- `docs/REPORT.pdf`: Technical report
- `src/`: Contains `main.c`, `producer.c`, `consumer.c`, and the `common/` directory (`utils.c`, `utils.h`).

## How to Build
To compile the project, navigate to the project root directory and run the following command:
```bash
make
./os_project experiment_.txt