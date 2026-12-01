<div align="center">
  <img src="assets/moka-logo.png" alt="Logo Moka" width="110" />
  <h1>Moka</h1>
  <p><strong>Scrivi in Java. Distribuisci in C11.</strong></p>
  <p>
    <a href="https://github.com/gianlucabalboni/moka/releases"><img src="https://img.shields.io/badge/version-0.1.1-blue.svg" alt="Version 0.1.1" /></a>
    <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-green.svg" alt="MIT License" /></a>
    <img src="https://img.shields.io/badge/target-C11-orange.svg" alt="Target C11" />
    <img src="https://img.shields.io/badge/platforms-Linux%20%7C%20macOS%20%7C%20Windows-lightgrey.svg" alt="Platforms" />
  </p>
  <p>
    <a href="#quick-start">Quick Start</a> •
    <a href="#esempi">Esempi</a> •
    <a href="#benchmark-moka-vs-openjdk-21">Benchmark</a> •
    <a href="#documentazione">Documentazione</a> •
    <a href="README.md">English</a>
  </p>
</div>

---

**Moka** è un linguaggio di programmazione staticamente tipizzato, con sintassi ispirata a Java, che compila ahead-of-time in **C11 standard** (`-std=c11 -O2 -pthread -lm`) **senza JVM, senza bytecode e senza dipendenze esterne**.

---

## Perché scegliere Moka al posto di Java?

| | Moka | Java (OpenJDK 21) |
|---|---|---|
| **Avvio a freddo (Cold Start)** | **`1.0 ms`** binario nativo | `31.9 ms` avvio JVM (`~31x` più lento) |
| **Generici** | **Monomorfizzati e unboxed** (`ArrayList<int>`, `HashMap<int, int>`, `PriorityQueue<int>`) | Type-erasure con boxing (`Integer` allocato su heap) |
| **Consumo di memoria** | **`13.91 MB`** (`ListInt`), **`118.05 MB`** (`DataStructuresBench`) | `76.04 MB` (`ListInt`), `285.52 MB` (`DataStructuresBench`) |
| **Distribuzione** | Un singolo eseguibile nativo standalone | Richiede JRE / JVM installata |
| **Interop con C** | Integrazione diretta `native` in C11 | Boilerplate JNI |

- **Ergonomia familiare da Java + Modalità Script**: scrivi in OOP completo (`class`, `extends`, `interface extends`, `abstract`, `final`, `try/catch/finally/throw`, `for-each`, diamond `<>`), oppure inizia subito con **funzioni e istruzioni top-level** senza dover dichiarare `class Main`.
- **Generici sui primitivi a zero overhead**: `ArrayList<int>`, `TreeMap<int, int>` e `PriorityQueue<int>` memorizzano valori `int32_t` contigui con **zero boxing**.
- **Self-Hosting verificato**: `stage1` compila se stesso generando C11 identico byte-per-byte (`stage1_gen1.c == stage1_gen2.c`).

---

## Quick Start

### Installazione / Aggiornamento dall'ultima Release

**Linux / macOS:**
```bash
curl -fsSL https://raw.githubusercontent.com/gianlucabalboni/moka/main/stage1/scripts/get-moka.sh | sh
```

**Windows (PowerShell):**
```powershell
irm https://raw.githubusercontent.com/gianlucabalboni/moka/main/stage1/scripts/get-moka.ps1 | iex
```

### Esegui il tuo primo programma

```bash
# Esegui al volo in modalità script (usa -O0: compila ed esegue in ~200 ms)
mokac -r hello.moka

# Compila un eseguibile standalone ottimizzato (-O2 di default)
mokac hello.moka -o hello && ./hello
```

<details>
<summary><strong>Compilazione e Installazione da Sorgente</strong></summary>

```bash
# 1. Compila e testa Stage 0 (compilatore bootstrap in C11)
make -C stage0 all

# 2. Compila Stage 1 tramite Stage 0, esegui tutte le suite di test e verifica il bootstrap
make -C stage1 all

# 3. Installa mokac, std/ e runtime/ in ~/.local/ (aggiunge `mokac` in ~/.local/bin)
make -C stage1 install

# Disinstalla globalmente in un colpo solo
make -C stage1 uninstall
```

</details>

---

## Esempi

### 1. Modalità Script (Funzioni e Istruzioni Top-Level)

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

### 2. Generici unboxed, `HashMap`, `ArrayList` e `for-each`

```moka
import std/Comparator;
import std/datastructures/ArrayList;
import std/datastructures/HashMap;
import std/datastructures/Hasher;
import std/datastructures/MapEntry;

// ArrayList<int> senza boxing + merge sort stabile
ArrayList<int> nums = new ArrayList<>();
nums.add(42);
nums.add(7);
nums.add(19);
nums.sort(new IntComparator());

for (int n : nums) {
    Console.println("num = " + n);
}

// HashMap<String, int> open-addressing (valori int non boxati)
HashMap<String, int> scores = new HashMap<>(new StringHasher());
scores.put("Alice", 95);
scores.put("Bob", 88);

for (MapEntry<String, int> entry : scores.entrySet()) {
    Console.println(entry.getKey() + " -> " + entry.getValue());
}
```

### 3. Eccezioni, Interfacce e `PriorityQueue`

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
    pq.remove(); // lancia NoSuchElementException su coda vuota
} catch (NoSuchElementException e) {
    Console.println("Eccezione catturata: " + e.getMessage());
}
```

---

## Benchmark (Moka vs OpenJDK 21)

Misurati con [`python3 benchmarks/run_benchmarks.py`](benchmarks/run_benchmarks.py) (mediana di 3 esecuzioni tramite `os.wait4`; dettagli completi in [benchmarks/README.it.md](benchmarks/README.it.md)):

| Benchmark | Descrizione | Tempo Moka | Tempo Java | Picco RSS Moka | Picco RSS Java |
|---|---|---:|---:|---:|---:|
| **Startup** | Hello World minimale (cold start) | **`1.0 ms`** | `31.9 ms` | **`13.91 MB`** | `42.14 MB` |
| **FibCpu** | `fib(42)` ricorsivo | **`485.5 ms`** | `1187.7 ms` | **`13.91 MB`** | `43.04 MB` |
| **ListInt** | `1.000.000` di `int` in `ArrayList` + somma | **`20.7 ms`** | `68.5 ms` | **`13.91 MB`** | `76.04 MB` |
| **GcStress** | `500.000` allocazioni temp + `1.000` nodi vivi | **`24.5 ms`** | `56.1 ms` | **`13.91 MB`** | `55.84 MB` |
| **DataStructuresBench** | 1M op ciascuna su `ArrayList`, `HashMap`, `TreeMap`, `PriorityQueue` | **`1904.1 ms`** | `2425.6 ms` | **`118.05 MB`** | `285.52 MB` |

In `DataStructuresBench` (1.000.000 operazioni insert/read/remove per struttura), Moka vince complessivamente (`1904.1 ms` vs `2425.6 ms`), con `PriorityQueue<int>` in **`348 ms`** vs **`759 ms`** (`~2.2x` più veloce) e `TreeMap<int, int>` in **`1107 ms`** vs **`1397 ms`**, riducendo il picco RSS di **`2.42x`**.

---

## Architettura

Il progetto segue una strategia di **bootstrapping (self-hosting)** in due stadi:

1. **[`stage0/`](stage0/README.md)** — Compilatore bootstrap minimale scritto in **C11** (`stage0/src/*.c`), con Arena Allocator e supporto al subset core del linguaggio.
2. **[`stage1/`](stage1/README.md)** — Compilatore **self-hosting** completo scritto in **Moka** (`stage1/src/*.moka`), dotato di:
   - **Tipi primitivi**: `int`, `long`, `float`, `double`, `byte`, `char`, `boolean` + `default(T)`
   - **OOP e Interfacce**: ereditarietà singola (`extends`), `super`, VTable, `interface` con ereditarietà (`interface A extends B, C`), `abstract`, `final`, `static class`, overloading, `instanceof` e downcast controllati
   - **Controllo di flusso e Modalità Script**: funzioni e istruzioni top-level, `for`, `for (T x : col)` (`for-each`), `while`, `switch`, `try / catch / finally / throw`
   - **Generici tramite Monomorfizzazione**: classi, interfacce e metodi generici per primitivi e oggetti
   - **Concorrenza e GC**: `Thread`, `Runnable`, `Mutex`, `synchronized`, Garbage Collector Mark-and-Sweep Stop-the-World
   - **Libreria Standard**: `String` (`Comparable<String>`, `hashCode` con cache, `trim`, `toCharArray`), `Console` (overload `print`/`println`, `read*` validati), `Sorting`, `Comparable<T>`, `Comparator<T>`, `Io`, `ByteBuffer`, `Math`, `std/Exceptions` e `std/datastructures/*` (`Iterator`, `Iterable`, `Collection`, `List`, `Queue`, `Deque`, `Set`, `Map`, `ArrayList`, `ArrayDeque`, `LinkedList`, `Stack`, `PriorityQueue`, `HashMap`, `HashSet`, `TreeMap`, `TreeSet`, `Collections`)

---

## Documentazione

| Italiano | English |
|---|---|
| [Indice Documentazione](docs/it/README.md) | [Documentation Index](docs/en/README.md) |
| [Guida al Linguaggio](docs/it/language-guide.md) | [Language Guide](docs/en/language-guide.md) |
| [Libreria Standard](docs/it/stdlib.md) | [Standard Library Reference](docs/en/stdlib.md) |
| [CLI, Installazione e Runtime](docs/it/cli-and-runtime.md) | [CLI, Installation & Runtime](docs/en/cli-and-runtime.md) |
| [Architettura Interna (Stage 0 & Stage 1)](docs/it/internals.md) | [Compiler Internals (Stage 0 & Stage 1)](docs/en/internals.md) |

---

## Struttura del Repository

<details>
<summary><strong>Esplora la struttura del progetto</strong></summary>

```text
moka/
├── LICENSE                # Licenza MIT
├── README.md              # Panoramica del progetto (English)
├── README.it.md           # Panoramica del progetto (Italiano)
├── assets/                # Logo del progetto
├── benchmarks/            # Suite di benchmark Moka vs Java
├── docs/                  # Documentazione linguaggio, stdlib e architettura (en/ & it/)
├── editors/               # Integrazioni per editor (VS Code)
├── examples/              # Programmi di esempio Moka
├── stage0/                # Compilatore bootstrap minimale in C11
└── stage1/                # Compilatore self-hosting, runtime, stdlib e test
    ├── Makefile
    ├── runtime/           # Runtime C11 (GC STW, eccezioni, pthread, monitor)
    ├── scripts/           # Script di installazione e release
    ├── src/               # Sorgenti compilatore Stage 1
    ├── std/               # Libreria standard Stage 1 completa
    ├── std_boot/          # Stdlib compatibile Stage 0 per compilare stage1/src
    └── tests/             # Suite di test end-to-end
```

</details>

---

## Licenza

Questo progetto è distribuito sotto [Licenza MIT](LICENSE).

Il logo di Moka (`assets/moka-logo.png`) e le relative icone semplificate per l'editor (`editors/vscode/images/*`) sono adattati da [OpenMoji](https://openmoji.org/), con licenza [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
