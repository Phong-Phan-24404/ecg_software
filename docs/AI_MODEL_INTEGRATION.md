# AI Model Integration Notes

## Project goal

This build targets the academic project:

**Design and implementation of a 1-D CNN on FPGA Kria KV260 for ECG signal classification supporting cardiovascular diagnosis research.**

The software remains an academic prototype/reporting application, not a commercial or standalone medical diagnostic product.

## Dataset and model behavior

The training notebook (`docs/simple-ecg-training-notebook.ipynb`) uses the Kaggle heartbeat dataset by Shayan Fazeli:

- `mitbih_train.csv`
- `mitbih_test.csv`

Each sample contains:

- 187 normalized ECG heartbeat points
- 1 label column at index 187

The Keras model input is:

```text
(batch, 187, 1)
```

The model output has 5 classes:

```text
0 = N = Normal
1 = S = Supraventricular
2 = V = Ventricular
3 = F = Fusion
4 = Q = Unknown
```

The deployed model file is:

```text
models/ecg_1dcnn_2d_dpu.xmodel
```

This xmodel was generated from the `.h5` model by Vitis AI quantization/compilation. The Conv1D network is represented as DPU-compatible 2D operations in the xmodel.

## Runtime modes

The code supports two modes:

### 1. WSL/development mode

Default CMake build:

```bash
cmake -S . -B build
cmake --build build -j
```

This mode does not require Vitis AI libraries. It uses a deterministic simulation classifier so the GUI/MVC flow can be developed and tested on WSL without DPU hardware.

The GUI labels this runtime as:

```text
WSL simulation
```

### 2. KV260/DPU mode

Build with:

```bash
cmake -S . -B build-kv260 -DECG_ENABLE_VITIS_AI=ON
cmake --build build-kv260 -j
```

This mode links against Vitis AI Runtime libraries and uses the DPU xmodel.

The GUI labels this runtime as:

```text
Vitis AI DPU
```

## Inference pipeline

The ECG processing pipeline is:

```text
CSV / serial ECG input
        ↓
DSP filtering and R-peak detection
        ↓
heartbeat segment extraction around R peak
        ↓
resample segment to 187 points
        ↓
normalize to [0, 1]
        ↓
1D-CNN / DPU xmodel inference
        ↓
class label + confidence
        ↓
GUI: current beat, recent beat table, class summary
```

The existing DSP plots are intentionally preserved because they are technical evidence for the thesis/report:

- Raw Data
- Butterworth band-pass output
- User-selected filtered signal
- Average Shape
- QRS/QT/PR duration
- Motion Artifact Point
- Analysis window

## MVC placement

The integration follows the existing MVC structure:

- **Model**
  - `EcgProcessor`
  - `IHeartbeatClassifier`
  - beat preprocessing and AI classification
- **View**
  - `FileWindow`
  - classical DSP plots
  - AI classification panel
- **Controller**
  - `FileController`
  - model loading
  - CSV playback
  - connecting frame results to the GUI

## Practical notes

- The Kaggle heartbeat dataset is already segmented and normalized, while the app receives continuous ECG. Therefore the app must detect R peaks and create heartbeat windows before inference.
- The app resamples each detected beat to 187 samples because the CNN was trained with 187-point heartbeat vectors.
- The WSL simulation runtime is only for UI/dev testing. It is not a replacement for DPU inference.
- For final FPGA/KV260 validation, build with `ECG_ENABLE_VITIS_AI=ON` on the board or in an environment with Vitis AI Runtime installed.
