# Riferimento Libreria Standard Moka

> 🌐 **Lingua**: [English](../en/stdlib.md) | **Italiano**

## Classi Core Caricate Automaticamente

Queste classi sono incluse automaticamente in ogni compilazione (salvo l'uso di `--no-stdlib`):

### `String` (`std/String.moka`) — Immutabile
- `int length()`
- `char charAt(int i)` / `byte byteAt(int i)`
- `byte[] bytes()` (copia difensiva), `char[] toCharArray()`
- `boolean equals(String other)`
- `int compareTo(String other)`, `int compareToIgnoreCase(String other)` (`implements Comparable<String>`)
- `int hashCode()` (FNV-1a con cache)
- `String concat(String other)` — restituisce una nuova `String` (immutabile)
- `String substring(int start, int end)`, `String trim()`
- `int toInt()`, `long toLong()`, `double toDouble()`, `float toFloat()` — lanciano `Exception` se il formato non è valido
- `static String fromInt(int n)`, `fromLong(long n)`, `fromDouble(double d)`, `fromFloat(float f)`, `fromBoolean(boolean b)`, `fromByte(byte b)`, `fromChar(char c)`

### `StringBuilder` (`std/StringBuilder.moka`)
- `StringBuilder()`, `StringBuilder(int initialCapacity)`, `StringBuilder(String initial)`
- `StringBuilder append(String | int | long | double | float | boolean | char)` — modifica sul posto con crescita ammortizzata O(1) e restituisce `this`
- `int length()`, `boolean isEmpty()`, `void clear()`, `char charAt(int i)`, `String toString()`

### `Console` (`std/Console.moka`)
- `static void print(...)` / `static void println(...)` — con overloading per `String`, `int`, `long`, `float`, `double`, `char`, `byte`, `boolean` (oltre a `println()` senza argomenti)
- `static void eprint(...)` / `static void eprintln(...)` — con overloading per `String`, `int`, `long`, `float`, `double`, `char`, `byte`, `boolean` (oltre a `eprintln()`)
- `static void printInt(int n)`
- `static String readLine()`
- `static int readInt()`, `long readLong()`, `float readFloat()`, `double readDouble()`, `byte readByte()`, `char readChar()`, `boolean readBoolean()` — leggono una riga e lanciano `Exception` su formato non valido, overflow o riga vuota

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

## Moduli su Richiesta (`import`)

### Concorrenza (`import std/Runnable;`, `import std/Thread;`, `import std/Mutex;`)
- `interface Runnable`: `void run()`
- `class Thread implements Runnable`: `Thread()`, `Thread(Runnable target)`, `void start()`, `void join()`, `static void sleep(int ms)`
- `class Mutex`: `Mutex()`, `void lock()`, `void unlock()`

### `Math` (`import std/Math;` oppure `import Math;`)
`public static class Math`:
- Costanti: `Math.PI`, `Math.E`
- `abs(int)`, `abs(long)`, `abs(double)`
- `min(int, int)`, `max(int, int)`, `min(double, double)`, `max(double, double)`
- `sqrt(double)`, `pow(double, double)`, `sin(double)`, `cos(double)`, `tan(double)`
- `log(double)`, `exp(double)`, `floor(double)`, `ceil(double)`, `round(double)`
- `random()` — restituisce un `double` pseudocasuale in `[0.0, 1.0)`

### Strutture Dati (`import std/datastructures/<Nome>;`)
Ispirate a `java.util`, con generici monomorfizzati senza boxing per i primitivi:
- **Interfacce**: `Iterator<T>`, `Iterable<T>`, `Collection<T>`, `List<T>`, `Queue<T>`, `Deque<T>`, `Set<T>`, `Map<K, V>`, `MapEntry<K, V>`, `Hasher<K>` (`IntHasher`, `StringHasher`, ecc.)
- **Liste, Code e Deque**: `ArrayList<T>`, `LinkedList<T>`, `ArrayDeque<T>`, `Stack<T>`, `PriorityQueue<T>` (min-heap binario con `Comparator<T>`)
- **Mappe e Set**: `HashMap<K, V>` (open addressing, linear probing), `HashSet<T>`, `TreeMap<K, V>` (albero AVL), `TreeSet<T>`
- **Utilità**: `Collections` (`sort`, `reverse`, `min`, `max`, `binarySearch`, ecc.)

### Confronto ed Eccezioni (`std/Comparable`, `std/Comparator`, `std/Exceptions`)
- `Comparable<T>`, `Comparator<T>` (`NaturalOrder<T>`, `ReverseOrder<T>`, `IntComparator`, `LongComparator`, `DoubleComparator`, `FloatComparator`, `CharComparator`, `ByteComparator`, `BooleanComparator`, `StringComparator`, `StringIgnoreCaseComparator`)
- Gerarchia eccezioni: `IndexOutOfBoundsException`, `NoSuchElementException`, `IllegalArgumentException`, `IllegalStateException`, `ConcurrentModificationException`, `NullPointerException`

### JSON (`import std/Json;`)
- `Json.parse(String input)` -> restituisce `JsonValue` (lancia `IllegalArgumentException` su errori di sintassi)
- `Json.stringify(JsonValue value)`, `Json.stringifyPretty(JsonValue value[, int indentSpaces])`
- `JsonValue`: `nullVal()`, `ofBool(boolean)`, `ofNumber(double)`, `ofInt(int)`, `ofString(String)`, `array()`, `object()`, `isNull()`/`isBool()`/`isNumber()`/`isString()`/`isArray()`/`isObject()`, `asBool()`/`asNumber()`/`asInt()`/`asLong()`/`asString()`/`asArray()`/`asObject()`, `get(int)`/`add(JsonValue)`/`has(String)`/`get(String)`/`put(String, JsonValue)`, `stringify()`, `stringifyPretty()`

### Socket di Rete (`import std/Socket;`)
Socket TCP/UDP in stile Python (IPv4 e IPv6, Linux/macOS/Windows):
- `new Socket()` (TCP IPv4) oppure `new Socket(int family, int sockType)` (`AF_INET()`, `AF_INET6()`, `SOCK_STREAM()`, `SOCK_DGRAM()`)
- TCP: `bind(host, port)`, `listen([backlog])`, `accept()`, `connect(host, port)`, `send(data|text)`, `sendAll(data|text)`, `recv(maxBytes)`, `recvText(maxBytes)`, `shutdown(how)`, `close()`
- UDP: `sendTo(data|text, host, port)`, `recvFrom(maxBytes)` -> `SocketPacket` (`data`, `text()`, `host`, `port`)
- Opzioni e DNS: `setReuseAddr(bool)`, `setTimeout(double seconds)`, `setBlocking(bool)`, `getLocalPort()`, `getPeerHost()`, `getPeerPort()`, `Socket.getHostByName(host)`, `Socket.getHostName()`
- Lancia `SocketException` su errori di rete/OS. Chiama `close()` esplicitamente (il GC non ha finalizzatori).

### Ordinamento e Utilità per Array (`import std/Sorting;`)
`public static class Sorting`:
- `sort(T[] arr, Comparator<T> cmp)`, `sortRange(T[] arr, int from, int to, Comparator<T> cmp)` — merge/insertion sort stabile per qualsiasi array primitivo, oggetto o generico
- `sort(T[] arr)` (per tipi `Comparable<T>`), più `sort(int[])`, `sort(long[])`, `sort(double[])`, `sort(float[])`, `sort(char[])`, `sort(byte[])`
- `binarySearch(T[] arr, T key, Comparator<T> cmp)`, `isSorted(T[] arr, Comparator<T> cmp)`, `reverse(T[] arr)`, `fill(T[] arr, T val)`
