# HandySignalSlot

A lightweight, thread-safe, header-friendly C++17 signal-slot library.

No dependencies beyond the C++ standard library. No macros. No code generation.

## Features

- **Four connection modes** — `Direct`, `Async`, `ThreadPool`, and `Detached`
- **Thread-safe** — All connect / disconnect / emit operations are protected by `std::shared_mutex`
- **Automatic lifetime management** — Use `shared_ptr` / `weak_ptr` member-function connections; the signal stores only a `weak_ptr` and removes expired connections automatically
- **RAII connection handle** — `Connection` and `ScopedConnection` for fine-grained control over slot lifetime
- **Block / Unblock** — Temporarily suppress a connection without disconnecting
- **Exception-safe emit** — Exceptions thrown inside slots are caught and swallowed, ensuring all remaining slots still execute
- **Built-in ThreadPool** — Fixed-size thread pool with optional queue size limit and graceful shutdown

## Requirements

- C++17 compiler (GCC 7+, Clang 5+, MSVC 2017+)
- CMake 3.16+

## Quick Start

### Build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

### Install

```bash
cmake --install build --prefix /your/install/path
```

### Integrate via CMake

```cmake
find_package(HandySignalSlot REQUIRED)
target_link_libraries(your_target PRIVATE HandySignalSlot::HandySignalSlot)
```

Or simply copy the `include/` and `src/` directories into your project and add the two `.cpp` files to your build.

### Connection Modes

- `Direct`: synchronous, invokes the slot immediately on the emitting thread
- `Async`: starts slots with `std::async` and waits for all async slots before `emit()` returns
- `ThreadPool`: enqueues slots into a `HandySignalSlot::ThreadPool`
- `Detached`: starts detached fire-and-forget threads; `emit()` returns without waiting for slot completion

### Compile-Time Member Function Connections

Member functions can be passed as non-type template parameters. This enables the member-thunk fast path for raw pointers and supports automatic lifetime tracking with `shared_ptr` / `weak_ptr`.

For lifecycle-safe member-function connections, the target must be managed by `shared_ptr` (or passed as `weak_ptr`). A raw pointer to a `Trackable` object that is not managed by `shared_ptr` is rejected, because its destruction cannot be synchronized with concurrent signal emission.


## Project Structure

```
HandySignalSlot/
├── include/
│   ├── Signal.hpp          // Signal<Args...> — core signal class
│   ├── SignalData.hpp      // Internal slot storage (thread-safe)
│   ├── SignalDataBase.h     // Abstract base for type erasure
│   ├── Connection.h         // Connection & ScopedConnection
│   ├── CommonTypes.h       // Shared types (ConnectionId, ConnectionType, etc.)
│   ├── Trackable.h          // Trackable base class
│   └── ThreadPool.hpp       // Built-in thread pool
├── src/
│   ├── Connection.cpp
│   └── Trackable.cpp
├── examples/
│   ├── basic_usage.cpp
│   ├── connection_types.cpp
│   ├── lifecycle_example.cpp
│   └── test_advanced.cpp
├── cmake/
│   └── HandySignalSlotConfig.cmake.in
└── CMakeLists.txt
```

## CMake Options

| Option | Default | Description |
|--------|---------|-------------|
| `HANDYSIGNALSLOT_BUILD_SHARED` | `OFF` | Build as shared library instead of static |
| `HANDYSIGNALSLOT_BUILD_EXAMPLES` | `ON` | Build example / test executables |
| `HANDYSIGNALSLOT_BUILD_TESTS` | `ON` | Build regression tests registered with CTest |

## License

MIT
