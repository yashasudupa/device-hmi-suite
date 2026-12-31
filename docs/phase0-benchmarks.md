## v0.1.0 Release Gate Status (2026-12-31)

| Check / Benchmark | Target / Scope | Measured Result | Status | Notes |
| :--- | :--- | :--- | :--- | :--- |
| CI & Containerized Build | `ubuntu:24.04` / `ci.yml` | Green; flashed NUCLEO-H753ZI @ `0x08000000` | PASS | No hardware SWD calls in CI |
| Static Analysis & Unit Tests | Firmware build + `ctest` | `8/8` `ctest`; Flash `67,680` B, `.bss` `3,472` B, `.dma_buf` `640` B | PASS | Baseline total `89,728` B |
| `PD8` → `PD9` Loopback Burst | `N` framed `USART3` packets (`0x24000D80`) | Deferred; pre-burst SWD zeros captured (`pre_20261231_094245`) | PENDING (UI-driven capture) | Do not record zero-delta as pass |
| `ORE` / Framing Fault Injection | `0x24000048` error & recovery check | Deferred until happy-path UI capture passes | PENDING (UI-driven capture) | Must follow loopback verification |
| Post-Fault Restoration Burst | `M` frames after recovery (`0x24000D80`) | Deferred until fault-injection capture passes | PENDING (UI-driven capture) | Confirms no `DMA1_Stream1` latch-up |
| `happy_n` SWD Snapshot | `artifacts/bench/happy_n_20261231_094837` | Pre/post SWD capture recorded; pending UI-driven `PD8` → `PD9` burst verification | PENDING (UI-driven capture) | Do not commit full `STM32CubeProgrammer_CLI` logs |