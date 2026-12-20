# Copilot Instructions — stm32h7-cortexa-qt-rel

- Strictly original, non-proprietary reference code (no employer/company IP, schematics, or product names).
- Target C++17/20 with `-Wall -Wextra -Wpedantic -Werror` and CMake/Ninja builds.
- Prefer RAII, `explicit` single-argument constructors, `noexcept` move constructors (`&&`), and `std::unique_lock` + `std::condition_variable` with predicate loops.
- Wrap C HAL/ISR callbacks in `extern "C"` and keep symbol linkage verifiable with `nm -C`.
- In Qt6/QML: never mutate `QObject` or QML state from worker threads; use `Qt::QueuedConnection` and `Q_PROPERTY` (`NOTIFY`).
- Keep hot paths O(1) or O(log n); avoid heap allocations inside ISR/DMA callbacks and document D-Cache/MPU coherency assumptions.
- Generate `GTest` unit-test stubs alongside new classes in `shared-core/tests/`.
