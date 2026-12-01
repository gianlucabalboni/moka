<div align="center">
  <img src="assets/moka-logo.png" alt="Moka Logo" width="110" />
  <h1>Moka</h1>
  <p><strong>Write Java. Ship C11.</strong></p>
  <p>
    <a href="https://github.com/gianlucabalboni/moka/releases"><img src="https://img.shields.io/badge/version-0.1.1-blue.svg" alt="Version 0.1.1" /></a>
    <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-green.svg" alt="MIT License" /></a>
    <img src="https://img.shields.io/badge/target-C11-orange.svg" alt="Target C11" />
    <img src="https://img.shields.io/badge/platforms-Linux%20%7C%20macOS%20%7C%20Windows-lightgrey.svg" alt="Platforms" />
  </p>
  <p>
    <a href="#quick-start">Quick Start</a> •
    <a href="#examples">Examples</a> •
    <a href="#benchmarks-moka-vs-openjdk-21">Benchmarks</a> •
    <a href="#documentation">Docs</a> •
    <a href="README.it.md">Italiano</a>
  </p>
</div>

---

**Moka** is a statically typed, Java-syntax programming language that compiles ahead-of-time to **standard C11** (`-std=c11 -O2 -pthread -lm`) with **zero JVM, zero bytecode, and zero external dependencies**.

---

## Why Moka instead of Java?

| | Moka | Java (OpenJDK 21) |
|---|---|---|
| **Cold Start** | **`1.0 ms`** native binary | `31.9 ms` JVM startup (`~31x` slower) |
| **Generics** | **Monomorphized & unboxed** (`ArrayList<int>`, `HashMap<int, int>`, `PriorityQueue<int>`) | Type-erased & boxed (`Integer` heap allocation per element) |
| **Memory Footprint** | **`13.91 MB`** (`ListInt`), **`118.05 MB`** (`DataStructuresBench`) | `76.04 MB` (`ListInt`), `285.52 MB` (`DataStructuresBench`) |
| **Deployment** | Single standalone native executable | Requires JRE / JVM runtime |
| **C Interop** | Direct `native` C11 integration | JNI boilerplate |

- **Familiar Java Ergonomics + Script Mode**: write full OOP (`class`, `extends`, `interface extends`, `abstract`, `final`, `try/catch/finally/throw`, `for-each`, diamond `<>`), or start immediately with **top-level statements and functions** without `class Main`.
- **Zero-Overhead Primitive Generics**: `ArrayList<int>`, `TreeMap<int, int>`, and `PriorityQueue<int>` store `int32_t` values contiguously with **zero boxing**.
- **Self-Hosting & Verified**: `stage1` compiles itself into byte-for-byte identical C11 (`stage1_gen1.c == stage1_gen2.c`).

---

## Quick Start

### Install / Update from Latest Release

**Linux / macOS:**
```bash
curl -fsSL https://raw.githubusercontent.com/gianlucabalboni/moka/main/stage1/scripts/get-moka.sh | sh
```

**Windows (PowerShell):**
```powershell
irm https://raw.githubusercontent.com/gianlucabalboni/moka/main/stage1/scripts/get-moka.ps1 | iex
```

### Run Your First Program

```bash
# Run immediately in script mode (uses -O0 for ~200 ms compile+run)
mokac -r hello.moka

# Build an optimized standalone binary (-O2 by default)
mokac hello.moka -o hello && ./hello
```

<details>
<summary><strong>Build & Install from Source</strong></summary>

```bash
# 1. Build and test Stage 0 (C11 bootstrap compiler)
make -C stage0 all

# 2. Build Stage 1 via Stage 0, run all test suites, and verify bootstrap fixed-point
make -C stage1 all

# 3. Install mokac, std/, and runtime/ to ~/.local/ (adds `mokac` to ~/.local/bin)
make -C stage1 install

# Uninstall globally at any time
make -C stage1 uninstall
```

</details>

---

## Examples

### 1. Script Mode (Top-Level Functions & Statements)

```moka
import std/Sorting;

int fibonacci(int n) {
    if (n <= 1) return n;
    return fibonacci(n - 1) + fibonacci(n - 2);
}

int[] nums = new int[4];
nums[0] = 42; nums[1] = 7; nums[2] = 19; nums[3] = fibonacci(6);
Sorting.sort(nums);

for (int n : nums) {
    Console.println(n);
}
```

### 2. Unboxed Generics, `HashMap`, `ArrayList` & `for-each`

```moka
import std/Comparator;
import std/datastructures/ArrayList;
import std/datastructures/HashMap;
import std/datastructures/Hasher;
import std/datastructures/MapEntry;

// Unboxed ArrayList<int> + stable merge sort
ArrayList<int> nums = new ArrayList<>();
nums.add(42);
nums.add(7);
nums.add(19);
nums.sort(new IntComparator());

for (int n : nums) {
    Console.println("num = " + n);
}

// Open-addressed HashMap<String, int> (unboxed int values)
HashMap<String, int> scores = new HashMap<>(new StringHasher());
scores.put("Alice", 95);
scores.put("Bob", 88);

for (MapEntry<String, int> entry : scores.entrySet()) {
    Console.println(entry.getKey() + " -> " + entry.getValue());
}
```

### 3. Exceptions, Interfaces & `PriorityQueue`

```moka
import std/Comparable;
import std/Comparator;
import std/datastructures/PriorityQueue;

class Job implements Comparable<Job> {
    public int priority;
    public String name;

    public Job(int priority, String name) {
        this.priority = priority;
        this.name = name;
    }

    public int compareTo(Job other) {
        if (this.priority < other.priority) return -1;
        if (this.priority > other.priority) return 1;
        return 0;
    }
}

PriorityQueue<Job> pq = new PriorityQueue<>(new NaturalOrder<Job>());
pq.offer(new Job(3, "low"));
pq.offer(new Job(1, "urgent"));
pq.offer(new Job(2, "normal"));

while (!pq.isEmpty()) {
    Job j = pq.poll();
    Console.println(j.name + " (" + j.priority + ")");
}

try {
    pq.remove(); // throws NoSuchElementException on empty queue
} catch (NoSuchElementException e) {
    Console.println("Caught: " + e.getMessage());
}
```

---

## Benchmarks (Moka vs OpenJDK 21)

Measured with [`python3 benchmarks/run_benchmarks.py`](benchmarks/run_benchmarks.py) (median of 3 runs via `os.wait4`; see [benchmarks/README.md](benchmarks/README.md) for full details):

| Benchmark | Description | Moka Time | Java Time | Moka Peak RSS | Java Peak RSS |
|---|---|---:|---:|---:|---:|
| **Startup** | Minimal Hello World (cold start) | **`1.0 ms`** | `31.9 ms` | **`13.91 MB`** | `42.14 MB` |
| **FibCpu** | Recursive `fib(42)` | **`485.5 ms`** | `1187.7 ms` | **`13.91 MB`** | `43.04 MB` |
| **ListInt** | `1,000,000` ints in `ArrayList` + sum | **`20.7 ms`** | `68.5 ms` | **`13.91 MB`** | `76.04 MB` |
| **GcStress** | `500,000` temp allocations + `1,000` live | **`24.5 ms`** | `56.1 ms` | **`13.91 MB`** | `55.84 MB` |
| **DataStructuresBench** | 1M ops each on `ArrayList`, `HashMap`, `TreeMap`, `PriorityQueue` | **`1904.1 ms`** | `2425.6 ms` | **`118.05 MB`** | `285.52 MB` |

In `DataStructuresBench` (1,000,000 insert/read/remove ops per structure), Moka wins overall (`1904.1 ms` vs `2425.6 ms`), with unboxed `PriorityQueue<int>` running in **`348 ms`** vs **`759 ms`** (`~2.2x` faster) and `TreeMap<int, int>` in **`1107 ms`** vs **`1397 ms`**, while cutting peak RSS by **`2.42x`**.

---

## Architecture

Moka uses a two-stage **self-hosting bootstrap** pipeline:

1. **[`stage0/`](stage0/README.md)** — Minimal bootstrap compiler written in **C11** (`stage0/src/*.c`), using an Arena Allocator and compiling the core language subset.
2. **[`stage1/`](stage1/README.md)** — Full **self-hosting** compiler written in **Moka** (`stage1/src/*.moka`), featuring:
   - **Primitives**: `int`, `long`, `float`, `double`, `byte`, `char`, `boolean` + `default(T)`
   - **OOP & Interfaces**: single inheritance (`extends`), `super`, VTable polymorphism, `interface` inheritance (`interface A extends B, C`), `abstract`, `final`, `static class`, overloading, `instanceof` & checked casts
   - **Control Flow & Script Mode**: top-level statements & functions, `for`, `for (T x : col)` (`for-each`), `while`, `switch`, `try / catch / finally / throw`
   - **Generics via Monomorphization**: classes, interfaces, and methods with primitive and reference arguments
   - **Concurrency & GC**: `Thread`, `Runnable`, `Mutex`, `synchronized`, cooperative Stop-the-World Mark-and-Sweep GC
   - **Standard Library**: `String` (`Comparable<String>`, cached `hashCode`, `trim`, `toCharArray`), `Console` (overloaded `print`/`println`, validated `read*`), `Sorting`, `Comparable<T>`, `Comparator<T>`, `Io`, `ByteBuffer`, `Math`, `std/Exceptions`, and `std/datastructures/*` (`Iterator`, `Iterable`, `Collection`, `List`, `Queue`, `Deque`, `Set`, `Map`, `ArrayList`, `ArrayDeque`, `LinkedList`, `Stack`, `PriorityQueue`, `HashMap`, `HashSet`, `TreeMap`, `TreeSet`, `Collections`)

---

## Documentation

| English | Italiano |
|---|---|
| [Documentation Index](docs/en/README.md) | [Indice Documentazione](docs/it/README.md) |
| [Language Guide](docs/en/language-guide.md) | [Guida al Linguaggio](docs/it/language-guide.md) |
| [Standard Library Reference](docs/en/stdlib.md) | [Libreria Standard](docs/it/stdlib.md) |
| [CLI, Installation & Runtime](docs/en/cli-and-runtime.md) | [CLI, Installazione e Runtime](docs/it/cli-and-runtime.md) |
| [Compiler Internals (Stage 0 & Stage 1)](docs/en/internals.md) | [Architettura Interna (Stage 0 & Stage 1)](docs/it/internals.md) |

---

## Repository Layout

<details>
<summary><strong>Explore project structure</strong></summary>

```text
moka/
├── LICENSE                # MIT License
├── README.md              # Project overview (English)
├── README.it.md           # Project overview (Italiano)
├── assets/                # Project logo
├── benchmarks/            # Moka vs Java benchmark suite
├── docs/                  # Language, stdlib & internals documentation (en/ & it/)
├── editors/               # Editor integrations (VS Code)
├── examples/              # Example Moka programs
├── stage0/                # Minimal C11 bootstrap compiler
└── stage1/                # Self-hosting Moka compiler, runtime, stdlib & tests
    ├── Makefile
    ├── runtime/           # C11 runtime (STW GC, exceptions, pthreads, monitors)
    ├── scripts/           # Install / release helper scripts
    ├── src/               # Stage 1 compiler sources (in Stage 0 Moka subset)
    ├── std/               # Full Stage 1 standard library
    ├── std_boot/          # Stage-0-compatible stdlib used to compile stage1/src
    └── tests/             # End-to-end test suite
```

</details>

---

## License

This project is licensed under the [MIT License](LICENSE).

The Moka logo (`assets/moka-logo.png`) and its simplified editor icons (`editors/vscode/images/*`) are adapted from [OpenMoji](https://openmoji.org/), licensed under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
