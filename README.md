# LBYARCH MP2 — Car Acceleration Calculator (C & x86-64 Scalar SIMD)

A hybrid **C** and **x86-64 NASM Assembly** program that computes integer 1KM acceleration values ($\text{m/s}^2$) for $Y$ cars stored in a $Y \times 3$ single-precision floating-point matrix using **functional scalar SIMD registers (`XMM0`–`XMM4`)** and **scalar single-precision SIMD instructions (`movss`, `subss`, `mulss`, `divss`, `cvtss2si`)**.

---

## 1. Problem Overview

Each car's 1KM acceleration test is represented as a row of three single-precision (`float`) values:
1. **Initial Velocity ($V_i$)** in $\text{km/h}$ (cold start at $0.0\text{ km/h}$ or hot start)
2. **Final Velocity ($V_f$)** in $\text{km/h}$ at the 1KM mark
3. **Time ($T$)** in seconds

### Formula & Conversion
$$\text{Acceleration (m/s}^2\text{)} = \frac{(V_f - V_i) \times \frac{1000\text{ m}}{3600\text{ s}}}{T}$$

Each floating-point acceleration result is converted to a 32-bit signed integer using IEEE-754 **round-to-nearest-even** (`cvtss2si` in x86-64 SSE / `lrintf` in C):

| Row | $V_i$ (km/h) | $V_f$ (km/h) | $T$ (s) | Exact ($\text{m/s}^2$) | Integer Output ($\text{m/s}^2$) |
| :-: | -----------: | -----------: | ------: | ---------------------: | ------------------------------: |
| 0 | `0.0` | `62.5` | `10.1` | `1.7189` | **`2`** |
| 1 | `60.0` | `122.3` | `5.5` | `3.1465` | **`3`** |
| 2 | `30.0` | `160.7` | `7.8` | `4.6546` | **`5`** |

---

## 2. Implementation Architecture

- **C Driver (`main.c`):**
  - Collects matrix inputs (interactive console input, piped `stdin`, specification sample matrix, and randomized benchmark matrices).
  - Dynamically allocates heap memory (`malloc`) for the contiguous $Y \times 3$ `float` matrix and `int` output arrays.
  - Calls both the C reference kernel (`compute_acceleration_c`) and the x86-64 assembly kernel (`compute_acceleration_asm`), verifies element-by-element output correctness, and prints results.
- **x86-64 Assembly Kernel (`accel.asm`):**
  - Follows the **Windows x64 Calling Convention**:
    - `ECX` (`RCX`): `int rows` ($Y$)
    - `RDX`: `const float *matrix` (contiguous $Y \times 3$ single-float array)
    - `R8`: `int *output` ($Y$-element integer output array)
  - Uses scalar SIMD registers (`XMM0`–`XMM4`) and scalar SIMD floating-point instructions:
    - `movss` — loads $V_i$, $V_f$, $T$, and conversion constants `1000.0f` and `3600.0f`
    - `subss` — computes $\Delta V = V_f - V_i$ ($\text{km/h}$)
    - `mulss` / `divss` — converts velocity from $\text{km/h}$ to $\text{m/s}$ and divides by $T$
    - `cvtss2si` — converts single-precision `float` acceleration to 32-bit `int`

---

## 3. Execution Time & Performance Analysis

### Test Environment
| Component | Specification |
| :--- | :--- |
| **Processor** | AMD Ryzen 5 5600 6-Core Processor (6 Cores / 12 Threads, 3.50 GHz) |
| **Memory** | 16 GB RAM |
| **OS** | Windows x86-64 |
| **Compiler** | GCC 14.2.0 (MinGW-W64 `x86_64-ucrt-posix-seh`, standard unoptimized build) |
| **Assembler** | NASM 2.16.01 (`-f win64`) |
| **Timer** | Windows `QueryPerformanceCounter` (kernel function timed exclusively over **30 runs** per size after 1 warm-up pass) |

### Average Execution Time (30 Runs per Matrix Size $Y$)

> Only the kernel function (`compute_acceleration_c` / `compute_acceleration_asm`) is timed; memory allocation, random data generation, and console I/O are excluded.

| Matrix Rows ($Y$) | C Kernel Avg Time (µs) | C Kernel Avg Time (ms) | x86-64 ASM Avg Time (µs) | x86-64 ASM Avg Time (ms) | Speedup (C / ASM) | Correctness Check |
| ----------------: | ---------------------: | ---------------------: | -----------------------: | -----------------------: | ----------------: | :---------------: |
| **10** | `0.6500 µs` | `0.000650 ms` | `0.0267 µs` | `0.000027 ms` | **24.38×** | `PASS (10/10)` |
| **100** | `6.2333 µs` | `0.006233 ms` | `0.1600 µs` | `0.000160 ms` | **38.96×** | `PASS (100/100)` |
| **1,000** | `64.7233 µs` | `0.064723 ms` | `1.3933 µs` | `0.001393 ms` | **46.45×** | `PASS (1000/1000)` |
| **10,000** | `693.6400 µs` | `0.693640 ms` | `13.7367 µs` | `0.013737 ms` | **50.50×** | `PASS (10000/10000)` |

### Short Performance Analysis
1. **Linear Time Complexity $\mathcal{O}(Y)$:** Both implementations scale linearly with the number of cars $Y$. In the x86-64 assembly kernel, increasing $Y$ by $10\times$ from $100 \rightarrow 1,000 \rightarrow 10,000$ scales average runtime proportionally (`0.1600 µs` $\rightarrow$ `1.3933 µs` $\rightarrow$ `13.7367 µs`, or roughly `~1.37 ns` per car at steady state). At $Y = 10$, fixed function call/return and timer-boundary overhead represent a slightly larger fraction of total time, yielding a `24.38×` speedup that rises and stabilizes near `46×–50×` for larger matrices.
2. **In-Register Scalar SIMD Pipeline vs. Stack Traffic:** In standard unoptimized (`-O0`) compilation, the C kernel spills and reloads local variables (`vi`, `vf`, `t`, `dv_kmh`, `dv_ms`, `accel`) to and from the stack frame on every iteration. By contrast, `accel.asm` hoists `1000.0f` (`xmm3`) and `3600.0f` (`xmm4`) into scalar SIMD registers once before the loop and keeps all intermediate arithmetic strictly inside `xmm0`–`xmm2`.
3. **Hardware `cvtss2si` vs. Runtime `lrintf()` Call Overhead:** To match IEEE-754 round-to-nearest-even semantics in C, calling `<math.h>`'s `lrintf()` incurs a function-call boundary into the C math library on each row under `-O0`. The x86-64 assembly kernel performs the exact same IEEE-754 conversion inline in a single scalar instruction (`cvtss2si eax, xmm1`) with zero call overhead.
4. **Spatial Locality & Cache Prefetching:** Storing the $Y \times 3$ matrix contiguously in row-major order (`12 bytes` per car) allows sequential pointer-stride traversal (`add rdx, 12`), enabling the CPU's L1 hardware prefetcher to stream cache lines without cache-miss stalls even at $Y = 10,000$ (`120 KB`, fitting comfortably within the Ryzen 5 5600's cache hierarchy).

---

## 4. Program Output & Correctness Check Screenshot

![Program Output and Correctness Check](screenshots/program_output.png)

---

## 5. Demo Video (Source Code, Compilation & Execution)

- **Walkthrough Video (5–10 mins):** *(Insert link to demo video here)*

---

## 6. Project Files & How to Build / Run

### Repository Structure
| File | Description |
| :--- | :--- |
| `main.c` | C main driver: input collection, `malloc` allocation, correctness verification, and 30-run high-resolution timer |
| `accel.asm` | x86-64 NASM kernel using Windows x64 ABI and scalar SIMD registers/instructions (`movss`, `subss`, `mulss`, `divss`, `cvtss2si`) |
| `build.bat` | Automated build script (assembles `accel.asm`, compiles `main.c`, and links `accel.exe`) |
| `run_suite.bat` | Builds the project and runs the full sample + 30-run benchmark verification suite |
| `sample_input.txt` | Specification sample input ($Y = 3$) for testing piped/manual execution |
| `screenshots/program_output.png` | Screenshot of compilation, execution, correctness checks, and benchmark results |

### Prerequisites
- **Windows x64**
- **NASM** (`2.16+`) in `PATH`
- **GCC** (MinGW-w64 64-bit) in `PATH`

### Build
```bat
.\build.bat
```
Or manually:
```bat
nasm -f win64 accel.asm -o accel.obj
gcc -c main.c -o main.obj -Wall -Wextra -m64
gcc main.obj accel.obj -o accel.exe -m64 -lm
```

### Run Modes
```bat
:: Interactive menu (custom matrix input, sample test, or 30-run benchmark)
.\accel.exe

:: Run specification sample verification + full 30-run benchmark suite directly
.\accel.exe --suite

:: Pipe raw specification-formatted matrix input from stdin
Get-Content sample_input.txt | .\accel.exe --stdin
```
