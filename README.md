# CAMAC — CAEN C111C Drivers & Data Acquisition Suite

C/C++ drivers, acquisition programs, and on-controller Lua scripts for operating a **CAEN C111C (Jenet) Ethernet CAMAC Crate Controller** and nuclear instrumentation modules (QDC/ADC, scalers, programmable clock, gate generator, NIM output register, and TDC).

> Preserves and expands the original repository description: **C111C Drivers** — CAMAC device drivers for different modules (ADC, Timer, QDC, TDC).

---

## 1. Project Overview

This repository provides a complete software stack for controlling CAMAC crates over Ethernet using the **CAEN C111C / ZP Engineering Jenet** crate controller:

- **Low-level ESONE/TCP transport (`crate_lib` v3.01)**: Implements 16-bit (`CSSA`) and 24-bit (`CFSA`) CAMAC Dataway operations, crate control (`CCCZ`, `CCCC`, `CCCI`, `CTCI`), LAM handling (`CTLM`, `CCLWT`, `LACK`, `CLMR`), crate scanning (`CSCAN`), block transfers (`BLKTRANSF`), asynchronous IRQ callbacks (`CRIRQ`), and raw ASCII commands (`CMDS`/`CMDSR`).
- **Modular CAMAC device drivers (`programs/modules/`)**: C wrappers for the CAEN C111C controller functions and individual CAMAC instrumentation modules (LeCroy 2228A, 2249A, 2323A, 2551, 3420, 4300B, 8501, and CES OR 1320).
- **Host-driven DAQ and spectroscopy applications (`activity/`, `espectros/`, `programs/`)**: C programs for pulse-height spectrum acquisition, coincidence Na-22 source activity measurements with hardware dead-time accounting, and diagnostic utilities.
- **On-controller Lua scripting (`jsm/`)**: The **Jenet Script Manager (`jsm`)** utility and Lua scripts that execute directly on the C111C controller's embedded Lua interpreter, streaming events over TCP or writing to NFS/RAM.
- **CERN ROOT post-processing (`espectros/`, `activity/`, `jsm/`)**: C++ utilities and ROOT macros for building and plotting channel histograms from acquired data.

---

## 2. Supported Hardware

Hardware specifications and CAMAC function codes below are cross-referenced against the manuals and technical data sheets provided in `datasheet/`.

### 2.1 Crate Controller

| Device | Hardware Summary (per `datasheet/C111C.pdf` Rev. 6) | Protocols / Ports | Driver Location | Status |
| :--- | :--- | :--- | :--- | :--- |
| **CAEN Mod. C111C (Jenet)** Ethernet CAMAC Crate Controller | Plugs into CAMAC slots 24–25; RISC processor running uClinux; 10/100 Ethernet RJ45 + front-panel serial port; local web server; 4 NIM inputs (with event counters), 4 NIM outputs (programmable pulse generators), 2 COMBO I/O (trigger/busy), 4 user LEDs, crate power-supply voltage monitoring | TCP `2000` (ASCII commands, block transfer control, Lua/JSM), TCP `2001` (framed binary ESONE commands), TCP `2002` (asynchronous IRQ notifications) | `programs/crate_lib/crate_lib/crate_lib.{c,h}`, `programs/modules/caen_c111c.{c,h}` | Implemented (`crate_lib` API v3.01; see `datasheet/C111C JENET CRATE LIBRARY.pdf`) |

### 2.2 CAMAC Modules with Dedicated C Drivers

| Module | Key Specifications (from `datasheet/`) | Implemented CAMAC Functions (`programs/modules/`) | Datasheet Functions Not Yet Implemented in Driver | Driver Files & Status |
| :--- | :--- | :--- | :--- | :--- |
| **CAEN C111C** (Controller NIM I/O) | 4 NIM in/out, 2 COMBO trigger/busy channels, pulse generator (width 88–616 ns in 88 ns steps, period 186.2–95325.2 µs in 93.1 µs steps) | ASCII commands via `CMDSR` (`nim_enablecombo`, `nim_cack`, `nim_getcev`, `nim_resetcev`, `nim_setievcnt`, `nim_geticnt`, `nim_reseticnt`, `nim_getins`, `nim_setpulse`, `nim_getpulse`, `nim_pulseoff`), `CBINR`, `CCCZ`, `CCCC`, `BLKBUFFS` | Front-panel LED control (`jn_led`, used only in Lua), voltage monitoring, web/EEPROM config | `programs/modules/caen_c111c.{c,h}` — Implemented (minor bugs in Section 12) |
| **LeCroy 2249A** (`2249A/SG/W`) | 12-channel charge-integrating ADC/QDC (`A=0..11`), 256 pC full scale, 10-bit resolution (0.25 pC/count) + bit-10 overflow, 60 µs digitizing time (`datasheet/lecroy-2249A-SG-W.pdf`) | `F(2) A(0..11)` read & clear on `A(11)` (`CSSA`), `F(24) A(1)` disable LAM, `F(26) A(1)` enable LAM, `BLKTRANSF` address scan (`OP_BLKSA`) | `F(0)` non-destructive read (used in `programs/test/test.c` & Lua), `F(8)` test LAM, `F(9)` clear module/LAM, `F(10)` clear LAM, `F(25)` test module (used in `programs/test/test.c`) | `programs/modules/lecroy_2249A.{c,h}` — Implemented (`Lreadf` precedence bug) |
| **LeCroy 2323 / 2323A** | Double-width Programmable Dual Gate & Delay Generator (`A=0,1`), 100 ns – 10 s gate (10-bit mantissa `M`, 3-bit characteristic `C`, latch bit `L`), 10/30/100/300 ns delay (`D`), NIM/ECL/TTL outputs (`datasheet/LeCroy 2323 Dual Gate Generator ECL.pdf`) | `F(1) A(0..1)` read programming word (`LreadGate`), `F(9) A(0..1)` stop gate (`LGateStop`), `F(17) A(0..1)` write word (`LsetGateFORMYCASE`, hardcoded 100 ns gate / 100 ns delay), `F(25) A(0..1)` start gate (`LGateStart`) — all via `CFSA` | Parameterized `F(17)` setter (currently hardcoded to 100 ns gate / 100 ns delay) | `programs/modules/lecroy_2323A.{c,h}` — Partial / Experimental |
| **LeCroy 2551** | 12-channel 24-bit NIM Scaler (`A=0..11`), DC–100 MHz, 10 ns double-pulse resolution, 16,777,215 counts/ch (cascadable to six 48-bit channels) (`datasheet/2551_4434_4448.pdf`) | `F(0) A(0..11)` read (`CFSA`), `F(2) A(0..11)` read & clear on `A(11)` (`CFSA`), `F(9) A(11)` clear all channels (`CFSA`) | `F(8)` test LAM, `F(24)` disable LAM, `F(25)` test increment all scalers, `F(26)` enable LAM | `programs/modules/lecroy_2551.{c,h}` — Implemented |
| **LeCroy 8501** | Programmable 3-Speed Clock Generator, 20 Hz – 20 MHz, 4 operating modes (Presettable Freq. Shift, Triggerable Freq. Shift, Interleaved/Continuous, Burst) (`datasheet/manualsplus_Lecroy_8501.pdf`, `datasheet/LeCroy 8501.pdf`) | Full manual command set via `CSSA`: `F(0) A(0..2)` (`LReadClockF2Count`, `LReadClockF3Count`, `LReadClockLAMReg`), `F(8)` (`LTestClockLAM`), `F(9)` (`LClearClock`), `F(10) A(0..2)` (`LClearClockLAM`), `F(16) A(0..3)` (`LSetClockF2Count`, `LSetClockF3Count`, `LSetClockRange`, `LSetClock`, `LSetClockFrequencies`), `F(24)` (`LDisableClockLAM`), `F(25)` (`LInitiateClock`), `F(26) A(0..4)` (`LSetClockMode`, `LEnableClockLAM`) | None (all documented CAMAC functions implemented) | `programs/modules/lecroy_8501.{c,h}` — Implemented (complete) |
| **LeCroy 3420 (CFD)** | 16-channel Constant Fraction Discriminator (`A=0..15`), individual 8-bit thresholds (0 to -1.4 V, 5.5 mV/step), 16-bit channel mask, common Dead Time & Output Width (25–250 ns, 4-bit each), 8-bit TQC current (0–10 mA, 40 µA/step) (`datasheet/3420.pdf`) | Full manual command set via `CSSA`: `F(0)`/`F(16) A(0..15)` (`L3420ReadThreshold`, `L3420WriteThreshold`, `L3420ReadThresholdMv`, `L3420SetThresholdMv`, `L3420SetAllThresholdsMv`), `F(1)`/`F(17) A(0)` (`L3420ReadMask`, `L3420WriteMask`, `L3420MaskChannel`), `F(1)`/`F(17) A(1)` (`L3420ReadDeadTimeWidth`, `L3420WriteDeadTimeWidth`, `L3420SetDeadTimeWidthNs`), `F(1)`/`F(17) A(2)` (`L3420ReadTQC`, `L3420WriteTQC`, `L3420SetTQCMa`), `F(25) A(0)` (`L3420Test`), plus `L3420InitDefaults()` | None (all documented CAMAC functions implemented) | `programs/modules/lecroy_3420.{c,h}` — Implemented (complete) |
| **LeCroy 4300B (FERA)** | 16-channel Fast Encoding & Readout ADC (`A=0..15`), 8–11 bit resolution (overflow = 2047), 8-bit pedestal memory, random or Q-stop sequential CAMAC readout with optional zero/overflow suppression, ECL FERA port (`datasheet/4300b.pdf`) | Full manual command set via `CSSA`: `F(0) A(0)` (`L4300BReadStatus`), `F(1) A(0..15)` (`L4300BReadPedestal`), `F(2) A(0..15)` (`L4300BReadChannel`, `L4300BReadAllChannels`, `L4300BReadSequential`, `L4300BDecodeCompressed`), `F(8)` (`L4300BTestLAM`), `F(9)` (`L4300BClear`), `F(10)` (`L4300BClearLAM`), `F(16) A(0)` (`L4300BWriteStatus`, `L4300BEnableLAM`, `L4300BDisableLAM`), `F(17) A(0..15)` (`L4300BWritePedestal`, `L4300BWriteAllPedestals`), `F(25)` (`L4300BTest`) | None (all documented CAMAC functions implemented) | `programs/modules/lecroy_4300B.{c,h}` — Implemented (complete) |
| **LeCroy 2228A** | 8-channel Octal Time-to-Digital Converter (`A=0..7`), Common Start / individual Stops, 11-bit time (`R1..R11`) + overflow (`R12`), switch-selectable 100/200/500 ns ranges (50/100/250 ps/count), ~100 µs digitizing time (`datasheet/2228A.pdf`) | Full manual command set via `CSSA`: `F(0) A(0..7)` (`L2228ARead`, `L2228AReadAllNoClear`), `F(2) A(0..7)` (`L2228AReadClear`, `L2228AReadAll`), `F(8)` (`L2228ATestLAM`), `F(9)` (`L2228AClear`), `F(10)` (`L2228AClearLAM`), `F(24)` (`L2228ADisableLAM`), `F(25)` (`L2228ATest`), `F(26)` (`L2228AEnableLAM`), plus `L2228ACountsToNs()` | None (all documented CAMAC functions implemented) | `programs/modules/lecroy_2228A.{c,h}` — Implemented (complete) |
| **CES OR 1320** | Creative Electronic Systems 16-Bit NIM Output Register (Rev. 2), LEMO 00 NIM outputs, normal or gated pulse mode (`datasheet/OR_1320_CAMAC_NIM_OUTPUT_REGISTER.pdf`) | Full manual command set via `CSSA`: `F(0) A(0)` (`LReadNimOut`), `F(6)`/`F(7) A(0..15)` (`LReadNimOutIdLow`/`High`), `F(8) A(0)` (`LTestNimOutLAM`), `F(9) A(0)` (`LClearNimOut`), `F(10) A(0)` (`LClearNimOutLAM`), `F(16) A(0)` (`LWordNimOut`/`FastLWordNimOut`), `F(18) A(0)` (`LSetNimOutPulse`), `F(21) A(0)` (`LResetNimOutBits`), `F(24) A(0)` (`LDisableNimOutPulse`), `F(25) A(0)` (`LExecNimOutPulse`), `F(26) A(0)` (`LEnableNimOutPulse`) | None (all documented CAMAC functions implemented) | `programs/modules/OR_1320.{c,h}` — Implemented (complete) |

### 2.3 Additional Hardware Referenced in Vendor Tests & Lua Examples

These modules have no dedicated C driver under `programs/modules/`, but are referenced in bundled vendor tests, Lua scripts, or source comments:

| Module | Function / Type | Reference in Repository | Notes |
| :--- | :--- | :--- | :--- |
| **CAEN C1205** | 16-channel QDC | `programs/crate_lib/jenet_block_test/jenet_block_test.c` | Vendor Q-stop (`OP_BLKFS`) block transfer test (`N=20`, `F=0, 9, 16, 26`) |
| **CAEN C219** | CAMAC I/O / Memory test target | `programs/crate_lib/jenet_block_test/c219_block_test.c` | Vendor Q-stop (`OP_BLKSS`) block write/read test (`N=12`, `F=0, 16, 17`) |
| **CAEN C414** | 8-channel TDC | `jsm/ejemplo_bueno.lua` | Vendor Lua example (`N=14`, `F=0, 9, 26`, `CCLWT`, `LACK`) |
| **LeCroy 821** | NIM Discriminator | `programs/measure/measure.c` (comments) | Controlled externally via C111C NIM output 4 veto signal |

### 2.4 Documented Instrumentation Hardware Without C Drivers (`datasheet/`)

The `datasheet/` directory includes manuals for additional laboratory CAMAC and NIM instruments that do **not** currently have drivers implemented in `programs/modules/`:

| Model | Function / Type | Datasheet File | Driver Status |
| :--- | :--- | :--- | :--- |
| **LeCroy 4434** | 32-Channel Latching Scaler (24-bit, ECL/TTL) | `datasheet/2551_4434_4448.pdf` | Pending (no C driver implemented) |
| **LeCroy 4448** | 48-Input Coincidence Register / Latch (ECL) | `datasheet/2551_4434_4448.pdf` | Pending (no C driver implemented) |
| **LeCroy (LRS) 222 / 222N** | Dual Gate Generator (NIM bin module) | `datasheet/LRS 222.pdf` | N/A — standalone NIM module (non-CAMAC) |

---

## 3. Software Architecture

The codebase follows a three-layer architecture for host-driven acquisition, alongside a parallel controller-side Lua execution path managed by `jsm`.

```mermaid
flowchart TB
    subgraph Host["Host PC (Linux / Win32)"]
        direction TB
        subgraph Apps["Applications & Analysis"]
            A1["espectros/espectro.c - Pulse test / DAQ"]
            A2["activity/na22activity.c - Na-22 Coincidence DAQ"]
            A3["programs/first, measure, test - Utilities"]
            A4["ROOT Tools - rootSpectrum.C, SpectrumDraw.C, server.cc, histograms.C"]
        end

        subgraph Drivers["Module Drivers"]
            D1["programs/modules - caen_c111c, lecroy_2228A/2249A/2323A/2551/3420/4300B/8501, OR_1320"]
            D2["Legacy Monolithic Driver - activity/Lecroy/2249A/lecroy_2249A.c"]
        end

        subgraph Transport["Transport Layer"]
            T1["crate_lib v3.01 - ESONE API, Sockets, IRQ Thread"]
            T2["jsm CLI - Jenet Script Manager"]
        end
    end

    subgraph Controller["CAEN C111C / Jenet CAMAC Crate Controller"]
        P2000["TCP 2000 CMD_PORT - ASCII, Block Control, Lua Control"]
        P2001["TCP 2001 BIN_PORT - STX/ETX Framed Binary ESONE"]
        P2002["TCP 2002 IRQ_PORT - Async LAM / COMBO / DEFAULT"]
        LUA["Embedded Lua Engine - ejemplo_bueno.lua, espectro_rene.lua"]
        DW["CAMAC Dataway - N, A, F, Q, X, Z, C, I, LAM"]
        NIM["Front-Panel NIM I/O - Pulse Gen, Combo 1/2, Out 1-4"]
    end

    subgraph Modules["CAMAC Crate Slots (N = 1..23)"]
        M1["LeCroy 2249A / 4300B QDC-ADC"]
        M2["LeCroy 2228A Octal TDC"]
        M3["LeCroy 3420 16-Ch CFD"]
        M4["LeCroy 2551 Scaler"]
        M5["LeCroy 8501 3-Speed Clock"]
        M6["LeCroy 2323A Dual Gate"]
        M7["CES OR 1320 NIM Output Reg"]
    end

    A1 --> D1
    A2 --> D2
    A3 --> D2
    A3 --> T1
    D1 --> T1
    D2 --> T1

    T1 <-->|"ASCII / BLKTRANSF"| P2000
    T1 <-->|"CFSA / CSSA / NOSOS"| P2001
    P2002 -->|"IRQ Events + A/CR Ack"| T1
    T2 <-->|"lua_setfile / lua_setrun"| P2000

    P2000 --> LUA
    LUA -->|"TCP 6666 stream"| A4
    P2000 --> NIM
    P2001 --> DW
    LUA --> DW
    DW <--> Modules
```

### Architectural Evolution

The repository contains two generations of the module driver layer:

1. **Legacy monolithic driver (`activity/Lecroy/2249A/lecroy_2249A.{c,h}`)**: Combines CAEN C111C controller functions and all five instrumentation modules into a single translation unit (~911 lines). Used by `activity/`, `activity/Lecroy/clock/`, `programs/measure/`, and legacy backups.
2. **Modular driver split (`programs/modules/`)**: Refactors the monolithic driver into separate source/header pairs (`caen_c111c`, `lecroy_2228A`, `lecroy_2249A`, `lecroy_2323A`, `lecroy_2551`, `lecroy_3420`, `lecroy_4300B`, `lecroy_8501`, `OR_1320`). Currently linked by `espectros/Makefile`.

---

## 4. Repository Structure

```text
camac/
├── README.md                              # Project documentation
├── .gitignore                             # Ignore rules for build outputs, logs, swaps, credentials
├── config/                                # Consolidated hardware & network configuration (JSON)
│   └── camac_crate.json                   # Crate inventory, controller IP, slot map & 3420/10 metadata
├── activity/                              # Na-22 coincidence activity measurement suite (legacy paths)
│   ├── Makefile                           # Builds na22 and optional ROOT targets
│   ├── na22activity.c                     # Na-22 coincidence + dead-time activity DAQ
│   ├── rootSpectrum.C                     # Incomplete ROOT batch wrapper for ./spectra
│   └── Lecroy/
│       ├── 2249A/                         # Legacy monolithic driver (all modules in one file)
│       │   ├── lecroy_2249A.{c,h}
│       │   └── lecroy_2249A.c~            # Editor backup file (tracked from initial commit)
│       ├── clock/                         # Diagnostic tools for probing CAMAC slots/functions
│       │   ├── Makefile
│       │   ├── read_clock.c               # Scans A=0..31 with F(0) on slot N=8
│       │   ├── test_function_code.c       # Sweeps A=0..7, F=0..31 on slot N=2
│       │   ├── output.txt                 # Captured diagnostic sweep output
│       │   └── prueba.txt                 # Captured diagnostic sweep output
│       └── crate_lib/                     # Duplicate copy of programs/crate_lib/
├── datasheet/                             # Hardware manuals & technical data sheets (PDF)
│   ├── C111C.pdf                          # CAEN Mod. C111C User's Manual (Rev. 6, Dec 2007)
│   ├── C111C JENET CRATE LIBRARY.pdf      # CAEN C111C C Library API v3.00 Manual
│   ├── lecroy-2249A-SG-W.pdf              # LeCroy 2249A / 2249SG / 2249W 12-Ch ADC Manual
│   ├── LeCroy 2323 Dual Gate Generator ECL.pdf # LeCroy 2323 Dual Gate & Delay Generator Spec
│   ├── 2551_4434_4448.pdf                 # LeCroy 2551 / 4434 Scalers & 4448 Coincidence Reg
│   ├── LeCroy 8501.pdf                    # LeCroy 8501 summary notes & C mapping
│   ├── manualsplus_Lecroy_8501.pdf        # LeCroy 8501 Full Technical Information Manual
│   ├── OR_1320_CAMAC_NIM_OUTPUT_REGISTER.pdf   # CES OR 1320 16-Bit NIM Output Register Manual
│   ├── 2228A.pdf                          # LeCroy 2228A / 2229 Octal TDC Manual
│   ├── 3420.pdf                           # LeCroy 3420 16-Ch CFD Manual
│   ├── 4300b.pdf                          # LeCroy 4300B 16-Ch FERA ADC Manual
│   └── LRS 222.pdf                        # LeCroy 222 / 222N NIM Dual Gate Generator Manual
├── espectros/                             # Active spectroscopy / CES OR 1320 test directory
│   ├── Makefile                           # Builds spectra against programs/crate_lib & programs/modules
│   ├── espectro.c                         # Current code: OR_1320 pulse test (IRQ DAQ commented out)
│   ├── espectro.back                      # Backup: coincidence activity + spectrum DAQ
│   ├── espectro.back2                     # Backup: single-channel QDC spectrum DAQ (COMBO_INT)
│   ├── rootSpectrum.C                     # Batch runner invoking ./spectra and generating <name>.lst
│   ├── rootSpectrum.back                  # Older ROOT histogram generator wrapper
│   ├── SpectrumDraw.C                     # Displays 10 histograms from background_1_43kv.root
│   └── datos.txt                          # Sample/generated output header (#PMT1)
├── jsm/                                   # Jenet Script Manager & on-controller Lua scripts
│   ├── README                             # Original ZP Engineering JSM 1.0 documentation
│   ├── Makefile                           # Builds ROOT socket server (socket) and ROOT tools
│   ├── src/
│   │   ├── jsm.{c,h}                      # JSM command-line client source (Linux/Win32)
│   │   ├── compile.txt                    # Manual gcc link command
│   │   └── jsm.{dsp,dsw}                  # Visual Studio 6 project files
│   ├── ejemplo_bueno.lua                  # Vendor example: CAEN C414 TDC readout to NFS file
│   ├── espectro.lua                       # Lua script: dual-slot QDC readout over TCP 6666
│   ├── espectro_rene.lua                  # Lua script: gate + NIM out + 2-slot QDC over TCP 6666
│   ├── prueba.lua                         # Lua script: 1000-event QDC readout to /ram/datos.txt
│   ├── server.cc                          # ROOT TServerSocket listener on port 6666 -> example.txt
│   ├── histograms.C                       # ROOT macro for live TCP histogram monitoring (NIKHEF 2010)
│   ├── rootSpectrum.C                     # ROOT batch acquisition & histogram builder
│   └── SpectrumDraw.C                     # Copy of espectros/SpectrumDraw.C
└── programs/                              # Core libraries, modular drivers, and basic utilities
    ├── crate_lib/                         # ZP Engineering JENET CRATE Library v3.01
    │   ├── Makefile                       # Builds 4 Linux test binaries (see Section 12 for BLK_OBJ bug)
    │   ├── crate_lib/crate_lib.{c,h}      # Core CAMAC-over-TCP library
    │   ├── crate_lib_win32.dsw            # Visual Studio 6 workspace
    │   ├── jenet_bin_test/                # ASCII vs binary NIM output benchmark
    │   ├── jenet_block_test/              # Block transfer tests (CAEN C1205 & C219)
    │   ├── jenet_cfsa_test/               # ASCII vs binary CFSA benchmark
    │   └── jenet_irq_test/                # LAM/COMBO/DEFAULT IRQ callback test
    ├── modules/                           # Refactored per-module C drivers & runtime config loader
    │   ├── caen_c111c.{c,h}
    │   ├── camac_config.{c,h}             # Pure-C JSON loader for config/camac_crate.json
    │   ├── lecroy_2228A.{c,h}
    │   ├── lecroy_2249A.{c,h}
    │   ├── lecroy_2323A.{c,h}
    │   ├── lecroy_2551.{c,h}
    │   ├── lecroy_3420.{c,h}
    │   ├── lecroy_4300B.{c,h}
    │   ├── lecroy_8501.{c,h}
    │   └── OR_1320.{c,h}
    ├── first/                             # Interactive C111C NIM pulse generator CLI (pGen)
    ├── measure/                           # VETO on/off QDC measurement (measure.c) & experimental espectro.c
    └── test/                              # Single-channel CAMAC F(25)/F(0) test at N=6 (mTest)
```

---

## 5. Dependencies and Prerequisites

| Dependency | Required By | Purpose | Notes |
| :--- | :--- | :--- | :--- |
| **Linux OS (POSIX)** | All Linux targets | POSIX sockets (`sys/socket.h`), `unistd.h`, `pthread` | Primary development and execution target |
| **GCC (`gcc`) & GNU Make (`make`)** | `programs/crate_lib`, `espectros`, `activity`, `programs/*`, `jsm/src` | C compilation and linking | Standard C toolchain |
| **POSIX Threads (`-lpthread`)** | All `crate_lib` clients | Asynchronous IRQ listener thread created by `CRIRQ()` | Linked via `-lpthread` |
| **Math Library (`-lm`)** | `espectros`, `activity`, `caen_c111c`, `lecroy_2323A` | `floor()`, `fmod()`, `pow()`, `exp()` | Linked via `-lm` |
| **G++ (`g++`) & CERN ROOT (`root-config`)** | `rootSpectrum.C`, `SpectrumDraw.C`, `jsm/server.cc`, `jsm/histograms.C` | `TFile`, `TH1F`, `TCanvas`, `TNtuple`, `TServerSocket`, `TSocket`, `TApplication` | Optional; only needed for ROOT targets (`rootprogram`, `rootdraw`, `socket`) |
| **Winsock2 / Visual Studio 6** | `crate_lib`, `jsm` (`#ifdef WIN32`) | Win32 compatibility | Legacy `.dsw`/`.dsp` project files included; Linux builds are primary |
| **Network access to C111C** | All runtime binaries | TCP ports `2000`, `2001`, `2002` (and `6666` for Lua TCP streaming) | Host and crate controller must be on reachable subnets |

---

## 6. Installation and Compilation

### 6.1 Building `crate_lib` and Vendor Diagnostic Tests

`programs/crate_lib/Makefile` uses relative paths and builds directly on Linux:

```bash
cd programs/crate_lib
make clean
make
```

This compiles `crate_lib/crate_lib.o` and produces four test executables: `jenet_cfsa_test_lx`, `jenet_irq_test_lx`, `jenet_bin_test_lx`, and `jenet_block_test_lx`.

> **Build warning**: Line 23 of `programs/crate_lib/Makefile` defines `BLK_OBJ = $(BIN_SRC:.c=.o)` instead of `$(BLK_SRC:.c=.o)`, so `jenet_block_test_lx` links `jenet_bin_test.o` unless that line is corrected or compiled manually:
> ```bash
> gcc -I ./crate_lib crate_lib/crate_lib.c jenet_block_test/jenet_block_test.c -o jenet_block_test_lx -lpthread
> ```

### 6.2 Building `espectros/spectra`

`espectros/Makefile` links against `programs/crate_lib/crate_lib/` and `programs/modules/`:

```bash
cd espectros
make
```

`espectros/Makefile` uses relative paths (`../programs/crate_lib/crate_lib` and `../programs/modules`) and links `camac_config.c` so `spectra` reads the controller IP and slot numbers from `config/camac_crate.json` at runtime without recompiling.

### 6.3 Building `jsm` (Jenet Script Manager)

`jsm/src/` does not include a `Makefile`; compile directly with `gcc`:

```bash
cd jsm/src
gcc -Wall -c jsm.c -o jsm.o
gcc -Wall -o ../jsm jsm.o
```

### 6.4 Building Legacy and ROOT Targets

Several subdirectories (`activity/`, `activity/Lecroy/clock/`, `jsm/`, `programs/first/`, `programs/measure/`, `programs/test/`) contain legacy `Makefile`s with environment-specific paths (`/opt/caen/c111c/crate_lib/crate_lib` and `/home/utfsm/rene/...`). Before running `make` in those directories, update `libPath` and `libPath_lecroy` to point to your local checkout paths.

Example for `activity/na22`:

```bash
cd activity
# Override legacy Makefile paths on the command line:
make libPath="$(pwd)/Lecroy/crate_lib/crate_lib" libPath_lecroy="$(pwd)/Lecroy/2249A" na22
```

For ROOT targets (requires `root-config` in `PATH`):

```bash
cd jsm
make socket        # Builds TCP port 6666 receiver (jsm/server.cc)

cd ../espectros
make rootdraw      # Builds SpectrumDraw.C viewer
```

### 6.5 Summary of Makefile Targets

| Directory | Default Target | Additional Targets | Out-of-the-Box Build Status |
| :--- | :--- | :--- | :--- |
| `programs/crate_lib/` | `jenet_cfsa_test_lx`, `jenet_irq_test_lx`, `jenet_bin_test_lx`, `jenet_block_test_lx` | `clean` | Builds cleanly (`jenet_block_test_lx` links wrong object; see 6.1) |
| `espectros/` | `spectra` | `rootprogram`, `rootdraw`, `visualspectrum` (missing `.C`), `clean` | `spectra` builds out of the box using relative paths and `config/camac_crate.json` |
| `activity/` | `na22` | `rootprogram` (broken C++), `histo_rimsky` (missing `.C`), `visualspectrum` (missing `.C`), `clean` | Requires overriding `libPath` and `libPath_lecroy` |
| `activity/Lecroy/clock/` | `test_function`, `read_clock` | Same ROOT targets as `activity/` | Requires overriding `libPath` and `libPath_lecroy` |
| `jsm/` | `spectra` (no `espectro.c` in `jsm/`) | `socket`, `rootprogram`, `visualspectrum` (missing `.C`), `clean` | Only `socket` and `rootprogram` have matching sources (requires ROOT) |
| `programs/first/` | `pGen` | `clean` | Requires overriding `libPath` |
| `programs/measure/` | `spectra` (from `measure.c`) | `clean` | Requires overriding `libPath` and `libPath_lecroy` |
| `programs/test/` | `mTest` | `clean` | Requires overriding `libPath` |

---

## 7. Configuration

Active crate inventory, controller networking, and module-specific physical/CAMAC settings are consolidated in a single versioned configuration file: **`config/camac_crate.json`**, loaded at runtime by `programs/modules/camac_config.{c,h}` and `programs/modules/lecroy_3420.{c,h}` (pure C, no external JSON libraries). Changes to IP addresses, module station assignments, or CFD registers take effect **without recompiling** (pass a custom path as `argv[1]`, set the `CAMAC_CONFIG` environment variable, or edit `config/camac_crate.json` in place).

### 7.1 Current CAMAC Crate Inventory & Network Configuration (`config/camac_crate.json`)

- **CAMAC Crate**: **DSP Technology Model 416** (25-slot IEEE 583 crate: normal stations `1–23`, control stations `24–25`).
- **Ethernet Controller**: **CAEN Mod. C111C** occupying physical slots `24–25` at **`192.168.1.105`** (TCP `2000` ASCII, `2001` Binary ESONE, `2002` IRQ).

| Physical Slot(s) | Width | Effective CAMAC `N` | Logical ID (`camac_crate.json`) | Manufacturer | Model | Function | Associated Driver |
| :--- | :---: | :---: | :--- | :--- | :--- | :--- | :--- |
| `14` | 1 | `N = 14` | `tdc_2228a` | LeCroy | `2228A` | Octal TDC | `programs/modules/lecroy_2228A.{c,h}` |
| `15` | 1 | `N = 15` | `clock_8501` | LeCroy | `8501` | Programmable 3-Speed Clock Generator | `programs/modules/lecroy_8501.{c,h}` |
| `16` | 1 | `N = 16` | `scaler_2551` | LeCroy | `2551` | 12-Channel 24-bit Scaler | `programs/modules/lecroy_2551.{c,h}` |
| `17` | 1 | `N = 17` | `fera_4300b` | LeCroy | `4300B` | 16-Channel FERA ADC | `programs/modules/lecroy_4300B.{c,h}` |
| `18` | 1 | `N = 18` | `qdc_2249a_1` | LeCroy | `2249A` | 12-Channel Charge-Integrating ADC (QDC) | `programs/modules/lecroy_2249A.{c,h}` |
| `19` | 1 | `N = 19` | `qdc_2249a_2` | LAB | `2249A` | 12-Channel ADC (2249A-compatible) | `programs/modules/lecroy_2249A.{c,h}` |
| `20` | 1 | `N = 20` | `cfd_3420` | LeCroy | `3420/10` | 16-Channel Constant Fraction Discriminator | `programs/modules/lecroy_3420.{c,h}` |
| `21` | 1 | `N = 21` | `nim_out_or1320` | CES | `OR 1320` | 16-Bit NIM Output Register | `programs/modules/OR_1320.{c,h}` |
| `22–23` | 2 | `N = 23`\* | `gate_2323` | LeCroy | `2323` | Programmable Dual Gate & Delay Generator | `programs/modules/lecroy_2323A.{c,h}` |
| `24–25` | 2 | Control (`N/A`) | *(controller)* | CAEN | `C111C` | Ethernet CAMAC Crate Controller (`192.168.1.105`) | `programs/modules/caen_c111c.{c,h}` |

> \* **Double-width station addressing**: Under IEEE Std 583 / EUR 4100e (and standard LeCroy double-width packaging), a double-width normal module occupying physical slots `22–23` engages the Dataway via its single 86-pin edge connector on the **rightmost station (`N = 23`)**. You can verify the active slot on the live crate with `CSCAN()` or `LreadGate()`; if a unit uses the left station instead, change `"effective_n"` in `config/camac_crate.json` without recompiling. The **CAEN C111C** occupies dedicated Control Station `25` plus slot `24` (`datasheet/C111C.pdf` p. 6–7) and is addressed over Ethernet rather than as a normal `N = 1..23` module.

### 7.2 Legacy Programs with Compiled-In Addresses & Slots

Older standalone programs under `activity/`, `programs/{first,measure,test}/`, and `jsm/` still embed historical IPs and slot numbers directly in their source files:

| Program / Script | Hardcoded Crate / Host IP | Hardcoded Slot (`N`) / Subaddress (`A`) | Notes |
| :--- | :--- | :--- | :--- |
| `espectros/espectro.c` | Loaded from `config/camac_crate.json` (`192.168.1.105`) | Loaded from `config/camac_crate.json` (`nim_out_or1320` → `N=21`, `qdc_2249a_1/2` → `N=18, 19`) | Runtime-configurable via `argv[1]` or `CAMAC_CONFIG` |
| `espectros/espectro.back2` | `192.168.1.105` | `N=11`, `A=11` | Legacy backup single-channel QDC DAQ |
| `activity/na22activity.c` | `192.168.1.102` | `N=9` (8501), `N=10` (2551), `N=11` (2249A) | Legacy coincidence + dead-time DAQ |
| `programs/measure/measure.c` | `192.168.1.101` | `N=6`, `A=11` | Legacy VETO off/on QDC measurement |
| `programs/{first,test}` & `crate_lib` tests | `192.168.0.98` (override via `argv[1]`) | `N=6` (`test.c`), `N=11`/`12`/`20` (`crate_lib` tests) | Diagnostic utilities |
| `jsm/espectro_rene.lua` | Host `192.168.1.11:6666` | `N=3` (2323A), `N=5` (OR 1320), `N=6,7` (2249A) | On-controller Lua script |

### 7.3 LeCroy 3420/10 CFD Configuration (Inside `config/camac_crate.json`)

The physical and programmable configuration of the laboratory **LeCroy 3420/10** (station `N = 20`) is stored inside the `"cfd_3420"` module entry of `config/camac_crate.json` and parsed directly by `programs/modules/lecroy_3420.{c,h}` (no duplicate config file).

The schema explicitly separates **read-only physical PCB metadata** (which requires opening the module and modifying resistors, delay-line taps, or jumpers, and is **never** written over CAMAC) from **CAMAC-programmable registers**:

#### Physical / PCB Parameters (Metadata Only — Require Hardware Intervention)

| Parameter | Current Lab Setting | Status / Meaning |
| :--- | :--- | :--- |
| Channels & input polarity | 16 channels, negative analog polarity, AC-coupled (750 ns) | Fixed hardware front-end (`datasheet/3420.pdf` p. 9) |
| Input impedance | `50 Ω` (`R13` and `R21` installed) | 10-pin SIP 100 Ω bussed networks installed on PCB (remove `R13`/`R21` for 100 Ω twisted-pair inputs) |
| Constant fraction (`f`) | `33.33 %` (`1/3`) nominal: `Rf1 = 100 Ω`, `Rf2 = 200 Ω`, `Rt = 100 Ω` | Factory nominal DIP-adapter values (`f = Rf1 / (Rf1 + Rf2)`, `Rf1 + Rf2 = 300 Ω`); **pending physical verification** (`verified: false`) |
| Delay lines | `Data Delay Devices 1505-10B` (available taps: `2, 4, 6, 8, 10 ns`) | **`10 ns` selected on all 16 channels** as an initial baseline; **pending experimental optimization** (`optimized: false`) via `t_delay = (1 - f) * t_rise` |
| Jumper `J1` | **Upper** position → Charge outputs in **NIM (`-16 mA`)** mode | Overrides TQC current-sink mode; Charge outputs deliver standard NIM pulses |
| Jumper `J2` | **Rear** position → Internal ECL termination **enabled** | Provides internal load for unused differential ECL discriminator outputs |

#### CAMAC-Programmable Parameters (Written by `L3420InitFromConfig`)

| Parameter | CAMAC Command | Valid Range / Encoding | Default in `config/camac_crate.json` |
| :--- | :--- | :--- | :--- |
| Individual channel thresholds (`0..15`) | `F(16) A(0..15)` / `F(0) A(0..15)` | 8-bit DAC on `W1..W8` / `R1..R8`: `0` to `-1.4 V` (`5.5 mV`/step; recommended `>= 20 mV`) | `40.0 mV` on all 16 channels |
| Channel mask | `F(17) A(0)` / `F(1) A(0)` | 16-bit word on `W1..W16` / `R1..R16` (bit `i = 1` masks channel `i`, `0` unmasks; `Z` clears mask) | `0x0000` (all unmasked) |
| Dead Time & Output Width | `F(17) A(1)` / `F(1) A(1)` | `W1..W4` Dead Time (`0..15`), `W5..W8` Width (`0..15`): `0x0 = 25 ns`, `0xF = 250 ns` (~16 ns steps). **Constraint: `Dead Time >= Output Width`** | `250 ns` / `250 ns` (`0xFF`) |
| Time-to-Charge (TQC) current | `F(17) A(2)` / `F(1) A(2)` | 8-bit DAC on `W1..W8` / `R1..R8`: `0..10 mA` (`40 µA`/step). Programmed on power-up for deterministic state; overridden on Charge outputs while `J1 = upper` (NIM mode) | `10.0 mA` (DAC `250`) |

#### Runtime Configuration & Initialization Example (Zero Hardcoded IPs or Slots)

```c
CamacCrateConfig crate;
L3420Config cfd;

if (CamacConfigLoad(NULL, &crate) == 0) {
    CamacConfigPrint(&crate);
    short cid = CamacInitFromConfig(&crate); /* Connects to controller.network.ip */

    /* Configure dual 2249A slots from crate inventory (N=18, N=19) */
    L2249ASetSlots(CamacConfigGetSlotById(&crate, "qdc_2249a_1"),
                   CamacConfigGetSlotById(&crate, "qdc_2249a_2"));

    /* Load 3420/10 metadata + registers from the same config/camac_crate.json (N=20) */
    if (L3420LoadConfigFile(NULL, &cfd) == 0) {
        L3420PrintConfig(&cfd);
        L3420InitFromConfig(cid, 0, &cfd); /* card=0 uses effective_n from JSON (N=20) */
    }
}
```

---

## 8. Usage and Practical Examples

### 8.1 Low-Level Crate Tests (`programs/crate_lib/`)

All vendor tests accept the C111C IP address as an optional first argument (default `192.168.0.98`):

```bash
# Compare ASCII, binary, and no-response CFSA throughput (F=17, N=6, A=0)
./programs/crate_lib/jenet_cfsa_test_lx 192.168.1.105

# Test NIM output toggling via ASCII vs binary NOSOS()
./programs/crate_lib/jenet_bin_test_lx 192.168.1.105

# Test LAM, COMBO, and front-panel Default button IRQ callbacks
./programs/crate_lib/jenet_irq_test_lx 192.168.1.105
```

### 8.2 Na-22 Coincidence Activity Measurement (`activity/na22`)

```text
./na22 [<num_events>] [<filename>] [<uCurie> <dd> <mm> <yyyy> [<time_delay>]]
```

| Argument | Description | Default |
| :--- | :--- | :--- |
| `num_events` | Number of `COMBO_INT` coincidence events to acquire | `10000` (`DEFAULT_EVENTS`) |
| `filename` | Output spectrum data file (also creates `<filename>.act`) | `na22.dat` |
| `uCurie` | Original manufacturer activity of the Na-22 source in µCi | Prompted interactively if omitted |
| `dd mm yyyy` | Source manufacturing date (day, month, year) for decay calculation (`t_1/2 = 2.6027 yr`) | Prompted interactively if omitted |
| `time_delay` | Pre-acquisition wait delay in minutes | `0` |

Example:

```bash
cd activity
./na22 50000 run01.dat 10.0 15 06 2020 0
```

### 8.3 Current `espectros/spectra` vs. Spectrum Acquisition Backups

- **Current `espectros/espectro.c`** takes no effective CLI arguments: it connects to `192.168.1.105`, enables `OR_1320` pulse mode on `N=21`, writes `0xFFFF` via `F(18) A(0)`, prints elapsed time, and closes the crate connection.
- **Previous spectrum acquisition version (`espectros/espectro.back2`)** uses:
  ```bash
  ./spectra <num_events> <filename>
  # Example:
  ./spectra 10000 ejemplo.dat
  ```
- **Batch acquisition wrapper (`espectros/rootSpectrum.C`)**:
  ```bash
  ./rootprogram <num_events> <base_filename> <num_runs>
  ```
  Invokes `./spectra <num_events> <base_filename><i>.dat` for `i = 1..num_runs` and records the generated filenames in `<base_filename>.lst`.

### 8.4 Interactive Pulse Generator (`programs/first/pGen`)

```bash
./programs/first/pGen 192.168.1.105
```

Prompts interactively for pulse period multiplier (× 93.1 µs, range 186.2–95325.2 µs), width multiplier (× 88 ns, range 88–616 ns), and polarity (`0` direct, `1` reverse), then sends `nim_setpulse` and enables NIM output 4 until stopped.

### 8.5 Managing On-Controller Lua Scripts (`jsm/jsm`)

| Command | Action |
| :--- | :--- |
| `./jsm -h` | Print JSM version and supported flags |
| `./jsm -ip <IP> -u <script.lua>` | Upload Lua script to C111C (`lua_setfile`) |
| `./jsm -ip <IP> -run` | Start executing uploaded script (`lua_setrun 1`) |
| `./jsm -ip <IP> -stop` | Stop running script (`lua_setrun 0`) |
| `./jsm -ip <IP> -s` | Store script in non-volatile memory (`lua_store`) |
| `./jsm -ip <IP> -rob <0\|1>` | Disable/enable Run-on-Boot (`ee_setrob`) |
| `./jsm -ip <IP> -d <file\|stdout>` | Download script from controller (`lua_getfile`) |
| `./jsm -ip <IP> -e <file\|stdout>` | Retrieve Lua error output (`lua_geterr`) |
| `./jsm -ip <IP> -l <file\|stdout>` | Retrieve Lua log output (`lua_getlog`) |

Typical TCP streaming workflow (`jsm/espectro_rene.lua` + `jsm/socket`):

```bash
# Terminal 1 (on host 192.168.1.11): start TCP port 6666 receiver
cd jsm
./socket

# Terminal 2: upload and run Lua readout script on the C111C
./jsm -ip 192.168.1.105 -u espectro_rene.lua
./jsm -ip 192.168.1.105 -run
```

---

## 9. CAMAC Communication and Data Acquisition Workflow

### 9.1 Transport Protocols (`crate_lib`)

When `CROPEN(ip)` is called, `crate_lib` opens **three simultaneous TCP connections** to the C111C controller and returns a `crate_id` handle (`0..127`):

1. **ASCII Command Channel (`CMD_PORT = 2000`)**: Used by `CMDS`, `CMDSR`, `BLKBUFFS`, and `BLKTRANSF`. Commands are carriage-return (`\r`) terminated strings (e.g., `nim_enablecombo 1 0\r`, `nim_cack 1\r`, `BLKSA 2 20 24 bin\r`).
2. **Binary ESONE Channel (`BIN_PORT = 2001`)**: Used by `CFSA`, `CSSA`, `CCCZ`, `CCCC`, `CCCI`, `CTCI`, `CTLM`, `CCLWT`, `LACK`, `CTSTAT`, `CLMR`, `CSCAN`, and `NOSOS`.
   - Frames are delimited by `STX` (`0x02`) and `ETX` (`0x04`), with byte stuffing (`STUFF = 0x10`) applied by `BIN_AdjustFrame()`.
   - **`CFSA(cid, &op)`** (`0x20`): 24-bit CAMAC Dataway cycle; sends `F`, `N`, `A`, and 3-byte little-endian `DATA`, and receives `Q`, `X`, and 24-bit `DATA`.
   - **`CSSA(cid, &op)`** (`0x21`): 16-bit CAMAC Dataway cycle; sends `F`, `N`, `A`, and 2-byte little-endian `DATA`, and receives `Q`, `X`, and 16-bit `DATA`.
   - **`CBINR(cid, 0)`**: Sets the `NO_BIN_RESPONSE` (`0xA0`) flag to suppress per-command replies for higher write throughput.
3. **Asynchronous IRQ Channel (`IRQ_PORT = 2002`)**: Monitored by a background thread spawned via `CRIRQ(cid, callback)`. Incoming messages begin with `'L'` (`LAM_INT`), `'C'` (`COMBO_INT`), or `'D'` (`DEFAULT_INT`), followed by hexadecimal IRQ data. After invoking the user callback, `crate_lib` automatically sends `"A\r"` on `sock_irq`.

### 9.2 Block Transfer Modes (`BLKTRANSF`)

`crate_lib` supports six CAMAC block transfer opcodes over `CMD_PORT` (in binary or ASCII transfer format via `blk_info.ascii_transf`):

| Opcode | Width | CAMAC Transfer Mode |
| :--- | :--- | :--- |
| `OP_BLKSS` / `OP_BLKFS` | 16-bit / 24-bit | **Q-stop** (repeat `N, A, F` until `Q = 0` or `totsize` reached) |
| `OP_BLKSR` / `OP_BLKFR` | 16-bit / 24-bit | **Q-repeat** (retry on `Q = 0` until `timeout`) |
| `OP_BLKSA` / `OP_BLKFA` | 16-bit / 24-bit | **Address scan** (increment `A`, then `N` across slots) |

### 9.3 Host-Driven IRQ Acquisition Sequence (e.g., `activity/na22activity.c`)

```mermaid
sequenceDiagram
    participant App as Host DAQ (na22activity.c)
    participant Lib as crate_lib (TCP + IRQ Thread)
    participant C111C as CAEN C111C Controller
    participant Crate as CAMAC Modules (Clock N=9, Scaler N=10, QDC N=11)

    App->>Lib: Linit("192.168.1.102")
    Lib->>C111C: CROPEN (TCP 2000, 2001, 2002)
    Lib->>Crate: CCCZ (Z) + CCCC (C)
    Lib->>C111C: BLKBUFFS 16, nim_enablecombo 1 0, nim_resetcev 1, nim_cack 1

    App->>Crate: LdisableLAM(9,10,11) -> F(24) A(1)
    App->>C111C: Lgen(616ns, 186.2us) -> nim_setpulse
    App->>Crate: LSetClock(N=9, 10kHz) -> F(16) A(2), A(3)
    App->>C111C: EnableScalerINHIBIT -> NOSOS(out=2, val=1)
    App->>Crate: LclearScaler(N=10) -> F(9) A(11)
    App->>C111C: DisableScalerINHIBIT -> NOSOS(out=2, val=0)

    App->>Lib: CRIRQ(CID, IRQHandler) + pthread_join(irq_tid)

    loop Until counter >= events
        C111C-->>Lib: TCP 2002: "C <hex>" (COMBO_INT)
        Lib->>App: IRQHandler(CID, COMBO_INT, irq_data)
        App->>Crate: usleep(60); CSSA F(2) N=11 A=10 (read PMT1)
        App->>Crate: CSSA F(2) N=11 A=11 (read PMT2 + clear QDC)
        App->>C111C: CMDSR("nim_cack 1\r")
        Lib-->>C111C: TCP 2002: "A\r"
    end

    App->>C111C: EnableScalerINHIBIT -> NOSOS(out=2, val=1)
    App->>Crate: LreadScaler(N=10, A=0,1,2,3,11) -> CFSA F(0)
    Note over App: Compute experiment_time, dead_time, real_time, activity (Bq)
    App->>Lib: Lclose(CID) -> CRCLOSE
```

- **Hardware timing notes verified from `datasheet/lecroy-2249A-SG-W.pdf`**:
  - The `usleep(60)` call at the start of `IRQHandler` in `activity/na22activity.c` and `espectros/espectro.back2` matches the **60 µs digitizing time** of the LeCroy 2249A after a `COMBO_INT` trigger arrives.
  - Reading channel `A(11)` with `F(2)` automatically clears the LeCroy 2249A registers and LAM (`F(2)·A(11)`).
  - In `programs/test/test.c`, asserting CAMAC Inhibit (`CCCI(cid, 1)`) before issuing `F(25)` activates the LeCroy 2249A built-in charge-injection test circuit, and `(op.DATA & 1023) * 256 / 1024` masks the 10-bit ADC value (removing the bit-10 overflow flag) and scales it to the 256 pC full-scale range (0.25 pC/count).

---

## 10. Data Formats and Output Files

All acquisition programs write plain-text ASCII files (tab- or space-delimited) or CERN ROOT files:

| Producer | Output File(s) | Format |
| :--- | :--- | :--- |
| `activity/na22activity.c` | `<filename>` (default `na22.dat`) | Two tab-separated integers per line: `<QDC_ch10>\t<QDC_ch11>\n` (raw LeCroy 2249A channel counts) |
| `activity/na22activity.c` | `<filename>.act` | Tab-separated summary table with header: `Data File`, `Activity` (Bq), `Experiment Time` (live time in s), `Events`, `Theorical Activity` (Bq) |
| `espectros/espectro.back2` | `<filename>` (default `datos.txt`) | Header `#PMT1\n` followed by one integer per line (`QDC N=11, A=11`) |
| `espectros/rootSpectrum.C` | `<base>.lst` + `<base><i>.dat` | Newline-separated list of generated `.dat` files |
| `programs/measure/measure.c` | `datosoff.txt`, `datoson.txt` | 5,000 raw QDC counts (`N=6, A=11`), one integer per line (VETO off vs. VETO on) |
| `jsm/server.cc` (`./socket`) | `example.txt` | 1,000 raw 86-byte ASCII packets received over TCP `6666` from Lua scripts (space-separated channel values) |
| `jsm/ejemplo_bueno.lua` | `/nfs/jsm/script/dati.raw` | Four space-separated TDC values per line (`inp1 inp2 inp3 inp4`) |
| `jsm/rootSpectrum.C` | `<fileName>.root` | CERN ROOT file containing `TH1F` histograms `histo1`..`histoN` (1200 bins, range `[0, 1200]`) |

---

## 11. Troubleshooting

| Symptom / Error | Likely Cause | Resolution |
| :--- | :--- | :--- |
| `Error: couldn't find the specific device at ip: ...` or `CROPEN` returns `-2` (`CRATE_CONNECT_ERROR`), `-3` (`CRATE_IRQ_ERROR`), or `-4` (`CRATE_BIN_ERROR`) | C111C IP unreachable, firewall blocking TCP `2000`/`2001`/`2002`, or another client holding the controller sockets | Verify connectivity (`ping <IP>`), confirm hardcoded IP in the source matches the crate controller, and check that no stale process holds open connections to ports `2000`–`2002`. |
| `make` fails with `No such file or directory` for `crate_lib.h` or `lecroy_2249A.h` | Legacy Makefiles hardcode `/opt/caen/c111c/...` or `/home/utfsm/rene/...` | Pass `libPath=...` and `libPath_lecroy=...` overrides to `make` or edit the Makefile variables to match your local repository path. |
| `espectros/spectra` exits immediately without acquiring spectrum events | Current `espectros/espectro.c` has `CRIRQ` and file I/O commented out and only executes `OR_1320` pulse commands on `N=21` | Refer to `espectros/espectro.back2` for the previous single-channel QDC acquisition logic, or `activity/na22activity.c` for coincidence DAQ. |
| `root-config: command not found` when building ROOT targets | CERN ROOT environment is not installed or sourced | Source ROOT (`source /path/to/root/bin/thisroot.sh`). Note that C acquisition binaries (`spectra`, `na22`, `pGen`, `jsm`) do **not** require ROOT. |
| `IRQHandler` stops receiving events after the first trigger | Using `caen_c111c.c:Lisr()` or missing `nim_cack 1\r` / `LACK(CID)` | Acknowledge each `COMBO_INT` with `nim_cack 1\r` (or each `LAM_INT` with `LACK(CID)` and module clear `F(2) A(11)` / `F(10)`). Do not call `pthread_exit()` until the target event count is reached. |
| `jenet_block_test_lx` executes NIM output test instead of C1205 block transfer | `programs/crate_lib/Makefile` sets `BLK_OBJ = $(BIN_SRC:.c=.o)` | Compile `jenet_block_test/jenet_block_test.c` directly with `gcc` (see Section 6.1). |
| `LSetClock` / `LSetClockFrequencies` prints `Frequency ... not allowed` or `do not share a common range` | Frequency is not one of the 19 supported discrete values (20 Hz – 20 MHz), or `f1`/`f2`/`f3` span both Low (`20 Hz–2 MHz`) and High (`200 Hz–20 MHz`) ranges | Pass discrete frequencies listed in `lecroy_8501.h`, ensuring `f1`, `f2`, and `f3` all fall within a single range (Low or High). |

---

## 12. Current Limitations and Implementation Status

### 12.1 Component Maturity Matrix

| Component | Status | Details |
| :--- | :--- | :--- |
| `programs/crate_lib/crate_lib/crate_lib.{c,h}` | **Implemented (Vendor v3.01)** | Production transport library. Minor defect: `CMDR()` reads from `sock_bin` instead of `sock_ascii`. |
| `programs/modules/caen_c111c.{c,h}` | **Implemented** | Core C111C helpers work. `LgenGetFrec()` return expression has operator-precedence/unit error (`1./(mult_per+1.)*93.1` instead of Hz); `Lisr()` exits the IRQ thread after 1 event. |
| `programs/modules/camac_config.{c,h}` | **Implemented** | Pure-C runtime loader for `config/camac_crate.json` (crate inventory, C111C IP/ports, physical slot occupancy vs. effective `N`, driver mapping, and `CamacInitFromConfig`). |
| `programs/modules/lecroy_2249A.{c,h}` | **Implemented** | `Lread`, `Lreadall`, `LreadallSlots`, `LreadBLOCK`, `LreadBLOCKSlot`, `LenableLAM`, `LdisableLAM`, and runtime `L2249ASetSlots()` (defaults updated to `18`/`19`). `Lreadf()` still has the legacy C precedence bug (`dato&(1023)*256/1024`). |
| `programs/modules/lecroy_2551.{c,h}` | **Implemented** | 24-bit read (`F(0)`), read-and-clear (`F(2)`), and clear (`F(9)`) via `CFSA`. LAM and test-increment (`F(8)`, `F(24)`, `F(25)`, `F(26)`) are not implemented. |
| `programs/modules/lecroy_8501.{c,h}` | **Implemented (Complete)** | Implements all CAMAC functions from the LeCroy 8501 manual: Modes 1–4 (`F(26) A(0..3)`), LAM enable/disable/test/read/clear (`F(26) A(4)`, `F(24)`, `F(8)`, `F(0) A(2)`, `F(10) A(0..2)`), 3-speed frequencies + Low/High range (`F(16) A(2)/A(3)`), `f2`/`f3` pulse counts (`F(16) A(0)/A(1)`, `F(0) A(0)/A(1)`), initiate (`F(25)`), and clear (`F(9)`). |
| `programs/modules/lecroy_3420.{c,h}` | **Implemented (Complete)** | Implements all LeCroy 3420 CFD CAMAC functions (`F(0)`/`F(16)` thresholds, `F(1)`/`F(17) A(0..2)` Mask/Dead Time/Width/TQC, `F(25)` Test), physical-unit helpers, and pure-C JSON integration (`L3420LoadConfigFile`, `L3420InitFromConfig`, `L3420PrintConfig`) reading directly from `config/camac_crate.json`. |
| `programs/modules/lecroy_4300B.{c,h}` | **Implemented (Complete)** | Implements all LeCroy 4300B FERA CAMAC functions: Status Register (`F(0)`/`F(16)`), 8-bit Pedestal Memory (`F(1)`/`F(17)`), random and Q-stop sequential readout (`F(2)`) with compressed-packet decoder, LAM (`F(8)`/`F(10)`/`CLE`), Clear (`F(9)`), and TRV Test (`F(25)`). |
| `programs/modules/lecroy_2228A.{c,h}` | **Implemented (Complete)** | Implements all LeCroy 2228A Octal TDC CAMAC functions: non-destructive read (`F(0)`), read/clear (`F(2)`), LAM (`F(8)`/`F(10)`/`F(24)`/`F(26)`), Clear (`F(9)`), internal Test (`F(25)`), and counts-to-ns conversion for 100/200/500 ns ranges. |
| `programs/modules/OR_1320.{c,h}` | **Implemented (Complete)** | Implements all 12 CAMAC functions from the CES OR 1320 manual (`F(0)`, `F(6)`, `F(7)`, `F(8)`, `F(9)`, `F(10)`, `F(16)`, `F(18)`, `F(21)`, `F(24)`, `F(25)`, `F(26)`) via `CSSA`. |
| `programs/modules/lecroy_2323A.{c,h}` | **Experimental / Partial** | `LGateStart()` sends `F(25) A(0..1)` per datasheet; `LsetGateFORMYCASE()` still hardcodes 100 ns gate + 100 ns delay, and `LreadGate()` has swapped `printf` arguments (`gate, add`). |
| `activity/na22activity.c` | **Implemented (Legacy Driver)** | Full coincidence + dead-time Na-22 DAQ; depends on legacy monolithic `lecroy_2249A.c` and hardcoded IP/slots. |
| `espectros/espectro.c` | **Experimental / In-Progress** | Reads controller IP and CES OR 1320 slot dynamically from `config/camac_crate.json`; IRQ acquisition loop remains commented out while testing `OR_1320` pulse outputs. |
| `jsm/src/jsm.{c,h}` | **Implemented (Vendor rel 1.0)** | Functional CLI tool for C111C Lua script management. |
| `jsm/*.lua` & `jsm/server.cc` | **Experimental** | Hardcoded IPs/slots; `jsm/espectro.lua` line 6 contains non-ASCII curly quotes (`’\n’`); `server.cc` reads fixed 86-byte chunks. |
| `programs/measure/espectro.c` | **Broken / Obsolete** | Invalid C callback call `CRIRQ(CID, data=Lisr)`. |
| `activity/rootSpectrum.C` | **Broken / Incomplete** | Non-compiling C++ (`Float_t* buffer1[]`, undefined `j`). |

### 12.2 Repository-Wide Technical Limitations

- **Legacy hardcoded configuration**: While active drivers (`programs/modules/camac_config.{c,h}`, `lecroy_3420.{c,h}`, `lecroy_2249A.{c,h}`) and `espectros/espectro.c` now load IP and station numbers from `config/camac_crate.json`, older legacy programs (`activity/na22activity.c`, `programs/measure/`, `jsm/*.lua`) still hardcode historical crate IPs and slots.
- **Duplicate source trees**: `activity/Lecroy/crate_lib/` duplicates `programs/crate_lib/`, and `activity/Lecroy/2249A/lecroy_2249A.{c,h}` duplicates the code refactored into `programs/modules/`.
- **Non-portable `fopen` mode**: Multiple programs open output files with `fopen(filename, "wr")` (non-standard mode; accepted by glibc as `"w"`).
- **Pre-existing tracked binaries**: Several compiled binaries, `.o` files, swap files (`.test.c.swp`), and logs (`CAENGECO2020SubscrFail_System.log`, `jsm/hola.log`) remain tracked from earlier commits; `.gitignore` prevents new ones from being added.

---

## 13. License, Authorship, and Acknowledgements

- **Repository Author**: Rene Rios (`dowiyogo@gmail.com`) — CAMAC module drivers, acquisition applications (`na22activity.c`, `espectro.c`, `programs/measure`, `programs/first`, `programs/test`), and Lua/ROOT acquisition scripts.
- **Third-Party Bundled Software**:
  - **JENET CRATE Library (`crate_lib` v3.01)** and `jenet_*_test` examples: Authored by **Mauro Vetuschi** (**ZP Engineering srl**, 2004–2008), with credits in source headers to **Sergei Shibaev** (`Sergei.Shibaev@ukaea.org.uk`) and **Fulvio Pompili** (`Fulvio.Pompili@lnf.infn.it`).
  - **JSM (Jenet Script Manager, rel 1.0, Jan 29, 2004)**: Authored by **ZP Engineering srl**.
  - **`jsm/histograms.C`**: Header attributes origin to `NIKHEF Project 2010`.
- **License**: **No license file or explicit software license is currently declared in this repository.** Users should contact the repository author before redistributing or reusing the code, and respect the original vendor terms for the bundled ZP Engineering components.
