# stm32h7-cortexa-qt-rel

IP-clean reference architecture bridging an **STM32H7x (ARM Cortex-M7)** real-time subsystem and a **Raspberry Pi Compute Module 4 (ARM Cortex-A, Embedded Linux + Qt6/QML)** host. Built as a hands-on systems engineering and interview-prep repository focusing on C++17/20, deterministic IPC, ABI boundaries, automated testing, and SDLC rigor.

## Repository Layout

- `.github/copilot-instructions.md` — Repository-wide coding, safety, and IP-clean guardrails
- `shared-core/` — Portable C++17 static library (`fia_core`) and GoogleTest unit tests
- `cm4-qt-hmi/` — Planned Qt6/QML HMI bridging `shared-core` via `Qt::QueuedConnection` and `Q_PROPERTY`
- `stm32h7-fw/` — Planned Cortex-M7 real-time I/O, DMA, and ISR boundary layer
- `cm4-linux/` — Planned Buildroot / Yocto configuration notes and image recipes
- `scripts/` — Build, test, and symbol-inspection helpers

## Phase 0 Status (`shared-core`)

Implemented and verified on host (**WSL2 Ubuntu 24.04, GCC 13.3.0, CMake + Ninja**):

- **`TelemetryFrame`**: 10-byte big-endian wire pack/unpack with `explicit` construction and bit-manipulation helpers to avoid struct-padding and endianness mismatches across targets.
- **`FrameQueue`**: Thread-safe FIFO using `std::mutex`, predicate-guarded `std::condition_variable`, RAII, and a `noexcept` move constructor.
- **`FrameFilter`**: Stateful functor (`operator()`), `const` getter, and `static` callback adapter with explicit `void*` context.
- **Boundary linkage**: `extern "C"` `mcu_rx_callback` entry point alongside a C++ overload taking `FrameQueue&`.

## Build, Test & Symbol Verification

```bash
cmake -S shared-core -B build/shared-core -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/shared-core
ctest --test-dir build/shared-core --output-on-failure

# Verify extern "C" stays unmangled while C++ overloads/methods demangle in nm -C
nm build/shared-core/libfia_core.a | grep -E "mcu_rx_callback|FrameFilter"
nm -C build/shared-core/libfia_core.a | grep -E "mcu_rx_callback|FrameFilter"