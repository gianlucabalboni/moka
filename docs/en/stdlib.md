# Moka Standard Library Reference

> 🌐 **Language**: **English** | [Italiano](../it/stdlib.md)

## Auto-Loaded Core Classes

These classes are automatically included in every compilation (unless `--no-stdlib` is passed):

### `String` (`std/String.moka`) — Immutable
- `int length()`
- `char charAt(int i)` / `byte byteAt(int i)`
- `byte[] bytes()` (defensive copy), `char[] toCharArray()`
- `boolean equals(String other)`
- `int compareTo(String other)`, `int compareToIgnoreCase(String other)` (`implements Comparable<String>`)
- `int hashCode()` (cached FNV-1a)
- `String concat(String other)` — returns a new `String` (immutable)
- `String substring(int start, int end)`, `String trim()`
- `int toInt()`, `long toLong()`, `double toDouble()`, `float toFloat()` — throw `Exception` on invalid input
- `static String fromInt(int n)`, `fromLong(long n)`, `fromDouble(double d)`, `fromFloat(float f)`, `fromBoolean(boolean b)`, `fromByte(byte b)`, `fromChar(char c)`

### `StringBuilder` (`std/StringBuilder.moka`)
- `StringBuilder()`, `StringBuilder(int initialCapacity)`, `StringBuilder(String initial)`
- `StringBuilder append(String | int | long | double | float | boolean | char)` — mutates in-place with amortized O(1) growth and returns `this`
- `int length()`, `boolean isEmpty()`, `void clear()`, `char charAt(int i)`, `String toString()`

### `Console` (`std/Console.moka`)
- `static void print(...)` / `static void println(...)` — overloaded for `String`, `int`, `long`, `float`, `double`, `char`, `byte`, `boolean` (plus `println()` with no arguments)
- `static void eprint(...)` / `static void eprintln(...)` — overloaded for `String`, `int`, `long`, `float`, `double`, `char`, `byte`, `boolean` (plus `eprintln()`)
- `static void printInt(int n)`
- `static String readLine()`
- `static int readInt()`, `long readLong()`, `float readFloat()`, `double readDouble()`, `byte readByte()`, `char readChar()`, `boolean readBoolean()` — read a line and throw `Exception` on invalid format, overflow, or empty input

### `Io` (`std/Io.moka`)
- `static String[] args()`, `static int argc()`, `static String argv(int index)`
- `static byte[] readFileBytes(String path)`
- `static boolean writeFileBytes(String path, byte[] data)`
- `static String readFile(String path)`
- `static boolean writeFile(String path, String content)`
- `static boolean removeFile(String path)`
- `static int exec(String cmd)`
- `static void exit(int code)`

### `ByteBuffer` (`std/ByteBuffer.moka`)
- `ByteBuffer(int initialCap)`
- `int length()`
- `void appendByte(byte b)`, `void appendBytes(byte[] src)`, `void appendString(String s)`, `void appendInt(int n)`
- `byte[] toBytes()`, `String toString()`

### `Exception` (`std/Exception.moka`)
- `Exception(String message)`
- `String getMessage()`

---

## On-Demand Modules (`import`)

### Concurrency (`import std/Runnable;`, `import std/Thread;`, `import std/Mutex;`)
- `interface Runnable`: `void run()`
- `class Thread implements Runnable`: `Thread()`, `Thread(Runnable target)`, `void start()`, `void join()`, `static void sleep(int ms)`
- `class Mutex`: `Mutex()`, `void lock()`, `void unlock()`

### `Math` (`import std/Math;` or `import Math;`)
`public static class Math`:
- Constants: `Math.PI`, `Math.E`
- `abs(int)`, `abs(long)`, `abs(double)`
- `min(int, int)`, `max(int, int)`, `min(double, double)`, `max(double, double)`
- `sqrt(double)`, `pow(double, double)`, `sin(double)`, `cos(double)`, `tan(double)`
- `log(double)`, `exp(double)`, `floor(double)`, `ceil(double)`, `round(double)`
- `random()` — returns a pseudorandom `double` in `[0.0, 1.0)`

### Data Structures (`import std/datastructures/<Name>;`)
Inspired by `java.util`, with unboxed generic support for primitives:
- **Interfaces**: `Iterator<T>`, `Iterable<T>`, `Collection<T>`, `List<T>`, `Queue<T>`, `Deque<T>`, `Set<T>`, `Map<K, V>`, `MapEntry<K, V>`, `Hasher<K>` (`IntHasher`, `StringHasher`, etc.)
- **Lists, Queues & Deques**: `ArrayList<T>`, `LinkedList<T>`, `ArrayDeque<T>`, `Stack<T>`, `PriorityQueue<T>` (binary min-heap with `Comparator<T>`)
- **Maps & Sets**: `HashMap<K, V>` (open addressing, linear probing), `HashSet<T>`, `TreeMap<K, V>` (AVL tree), `TreeSet<T>`
- **Utilities**: `Collections` (`sort`, `reverse`, `min`, `max`, `binarySearch`, etc.)

### Comparison & Exceptions (`std/Comparable`, `std/Comparator`, `std/Exceptions`)
- `Comparable<T>`, `Comparator<T>` (`NaturalOrder<T>`, `ReverseOrder<T>`, `IntComparator`, `LongComparator`, `DoubleComparator`, `FloatComparator`, `CharComparator`, `ByteComparator`, `BooleanComparator`, `StringComparator`, `StringIgnoreCaseComparator`)
- Exception hierarchy: `IndexOutOfBoundsException`, `NoSuchElementException`, `IllegalArgumentException`, `IllegalStateException`, `ConcurrentModificationException`, `NullPointerException`

### JSON (`import std/Json;`)
- `Json.parse(String input)` -> returns `JsonValue` (throws `IllegalArgumentException` on syntax error)
- `Json.stringify(JsonValue value)`, `Json.stringifyPretty(JsonValue value[, int indentSpaces])`
- `JsonValue`: `nullVal()`, `ofBool(boolean)`, `ofNumber(double)`, `ofInt(int)`, `ofString(String)`, `array()`, `object()`, `isNull()`/`isBool()`/`isNumber()`/`isString()`/`isArray()`/`isObject()`, `asBool()`/`asNumber()`/`asInt()`/`asLong()`/`asString()`/`asArray()`/`asObject()`, `get(int)`/`add(JsonValue)`/`has(String)`/`get(String)`/`put(String, JsonValue)`, `stringify()`, `stringifyPretty()`

### Network Sockets (`import std/Socket;`)
Python-style TCP/UDP sockets (IPv4 & IPv6, Linux/macOS/Windows):
- `new Socket()` (IPv4 TCP) or `new Socket(int family, int sockType)` (`AF_INET()`, `AF_INET6()`, `SOCK_STREAM()`, `SOCK_DGRAM()`)
- TCP: `bind(host, port)`, `listen([backlog])`, `accept()`, `connect(host, port)`, `send(data|text)`, `sendAll(data|text)`, `recv(maxBytes)`, `recvText(maxBytes)`, `shutdown(how)`, `close()`
- UDP: `sendTo(data|text, host, port)`, `recvFrom(maxBytes)` -> `SocketPacket` (`data`, `text()`, `host`, `port`)
- Options & DNS: `setReuseAddr(bool)`, `setTimeout(double seconds)`, `setBlocking(bool)`, `getLocalPort()`, `getPeerHost()`, `getPeerPort()`, `Socket.getHostByName(host)`, `Socket.getHostName()`
- Throws `SocketException` on network/OS errors. Call `close()` explicitly (no GC finalizers).

### Array Sorting & Utilities (`import std/Sorting;`)
`public static class Sorting`:
- `sort(T[] arr, Comparator<T> cmp)`, `sortRange(T[] arr, int from, int to, Comparator<T> cmp)` — stable hybrid insertion/merge sort for any primitive, reference, or generic array
- `sort(T[] arr)` (for `Comparable<T>`), plus `sort(int[])`, `sort(long[])`, `sort(double[])`, `sort(float[])`, `sort(char[])`, `sort(byte[])`
- `binarySearch(T[] arr, T key, Comparator<T> cmp)`, `isSorted(T[] arr, Comparator<T> cmp)`, `reverse(T[] arr)`, `fill(T[] arr, T val)`
