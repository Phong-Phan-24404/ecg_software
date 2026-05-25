# ECG Signal Processing & AI Classification

Academic prototype for ECG digital signal processing and FPGA-oriented AI classification.

Final project target:

> Design and implementation of a 1-D CNN on FPGA Kria KV260 for ECG signal classification supporting cardiovascular diagnosis research.

This repository contains a Qt/C++ MVC application that keeps the original DSP demonstration plots and adds an AI classification panel for a Vitis AI `.xmodel` generated from a Keras `.h5` model.

## Features

### Classical DSP / ECG analysis

- CSV playback and real-time serial input modes
- Raw ECG plot
- Butterworth band-pass filtered signal
- User-selected filtered signal
- R-peak detection
- Average Shape waveform
- QRS duration
- QT duration
- PR duration
- Motion artifact score

### AI classification

- 1D-CNN heartbeat classification workflow
- MIT-BIH/Kaggle heartbeat class mapping:
  - `N` = Normal
  - `S` = Supraventricular
  - `V` = Ventricular
  - `F` = Fusion
  - `Q` = Unknown
- Vitis AI `.xmodel` model loading
- GUI panel with:
  - model status
  - runtime mode
  - current beat prediction
  - confidence
  - recent beats table
  - class summary
- WSL simulation mode for development without DPU hardware
- KV260/DPU mode through Vitis AI Runtime

## Repository layout

```text
src/
  ai/
    beat_preprocessor.*        # ECG beat -> 187-sample model input
    heartbeat_classifier.*     # WSL simulation and Vitis AI classifier abstraction
  controllers.*                # MVC controller layer
  ecg_processor.*              # DSP + R-peak + average beat + AI trigger
  sources.*                    # CSV/serial sources
  strategies.*                 # DSP filters
  views.*                      # Qt GUI view layer
models/
  ecg_1dcnn_2d_dpu.xmodel      # Vitis AI DPU model
  baseline_cnn_mitbih.h5       # reference Keras model
docs/
  AI_MODEL_INTEGRATION.md
  simple-ecg-training-notebook.ipynb
scripts/
  build_wsl.sh
  run_wsl.sh
  build_kv260.sh
  run_kv260.sh
  package_for_kv260.sh
```

## Build on WSL / Ubuntu development machine

Install dependencies and build:

```bash
./scripts/build_wsl.sh --install-deps
```

Or if dependencies are already installed:

```bash
./scripts/build_wsl.sh
```

Run:

```bash
./scripts/run_wsl.sh
```

This build uses the **WSL simulation** AI runtime. It is useful for UI/MVC/software development but does not execute the real DPU xmodel.

## Build on Kria KV260 with Vitis AI Runtime

First make sure the board image has Vitis AI Runtime available.

Build:

```bash
./scripts/build_kv260.sh --install-deps
```

Run:

```bash
./scripts/run_kv260.sh
```

If the xmodel is stored elsewhere:

```bash
export ECG_XMODEL_PATH=/path/to/ecg_1dcnn_2d_dpu.xmodel
./scripts/run_kv260.sh
```

The KV260 build enables:

```bash
-DECG_ENABLE_VITIS_AI=ON
```

and links against VART/XIR runtime libraries.

## Environment Setup on Kria KV260 (Recommended)

For a fresh Kria KV260 after pulling the repository, use the automated environment setup script to install all required dependencies:

```bash
chmod +x scripts/setup_kv260_env.sh
./scripts/setup_kv260_env.sh
```

This script will:

- Update system packages
- Install build essentials (cmake, gcc/g++)
- Install Qt5 development libraries
- Check for Vitis AI Runtime (libvart-runner, libxir)
- Print clear status for each step
- Exit with error if critical components are missing

After setup, build the project:

```bash
./scripts/build_kv260.sh
```

The setup script is safe to run multiple times and detects the Kria KV260 environment automatically.

## Manual CMake commands

WSL/dev mode:

```bash
cmake -S . -B build -DECG_ENABLE_VITIS_AI=OFF
cmake --build build -j
```

KV260/DPU mode:

```bash
cmake -S . -B build-kv260 -DECG_ENABLE_VITIS_AI=ON
cmake --build build-kv260 -j
```

## AI model input behavior

The training notebook uses the Kaggle heartbeat dataset. Each heartbeat sample has 187 normalized points and one label column.

The C++ application receives continuous ECG, so it performs:

```text
continuous ECG
  -> DSP filter
  -> R-peak detection
  -> beat window extraction
  -> resample to 187 samples
  -> normalize to [0, 1]
  -> AI inference
  -> class + confidence
```

See `docs/AI_MODEL_INTEGRATION.md` for details.

## Notes for academic reporting

The software intentionally preserves the DSP plots instead of hiding them, because they demonstrate:

- raw signal behavior
- filter behavior
- R-peak detection
- average waveform construction
- ECG morphology measurement
- artifact scoring

The AI panel demonstrates the additional classification layer on top of the DSP pipeline.

## Important limitation

This project is an academic prototype and research demonstration. It is not a certified medical device and must not be used as an independent clinical diagnostic tool.
