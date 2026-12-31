# Object Recognition (TinyML)

[Back to the main guide](../../README.md)

A small neural network on the ESP32-CAM decides what is in front of the hand: `none`, `cylinder`, `sphere` or `card`. The main board uses the answer to choose the grip.

| Written | Tested on PC | Compiles for ESP32 | Runs in ESP32 emulator | Tested with real camera |
|:---:|:---:|:---:|:---:|:---:|
| Yes | Yes | Yes | Yes, with drawn pictures | **Not yet** |

> **Important:** the included model was trained on computer-drawn shapes, not photos. Its test score says nothing about real objects. Retrain it with your own photos before relying on it.

## 1. How it works

```mermaid
flowchart LR
    P["96x96 grey picture"] --> S["shrink to 24x24"] --> C1["8 filters"] --> C2["16 filters"] --> D["4 scores"] --> R["object + how sure"]
```

The circuit is the [camera circuit](../camera_capture/README.md). The result goes to the main board over the [board link](../board_communication/README.md).

## 2. Code files

| Purpose | File |
|---|---|
| Recognition in C | [tinyml_vision.c](../../src/vision/tinyml_vision.c) |
| Trained model (generated) | [vision_model.h](../../src/vision/vision_model.h) |
| Training program | [train.py](../../tools/vision/train.py) |
| Taking photos with the ESP32-CAM | [capture_images.py](../../tools/vision/capture_images.py) |
| Camera board program | [camera_node.ino](../../examples/camera_node/camera_node.ino) |
| Test pictures | [vision_testset.bin](../../tests/data/vision_testset.bin) |

**Libraries to install:** `numpy` for training, `pyserial` for taking photos. Nothing for Arduino.

## 3. Results on synthetic pictures

| Check | Result |
|---|---|
| Unseen drawn pictures, in Python | 1999 of 2000 correct |
| Test pictures, in C | 48 of 48 correct, and all equal to Python |
| Camera firmware in the ESP32 emulator | 147 of 147 packets received without error |

## 4. Train it with real photos

1. Upload `camera_node` to the ESP32-CAM and close the Serial Monitor.
2. Take at least 100 photos of each class. Change the object, distance, light and background.

   ```powershell
   python -m pip install numpy pyserial
   python tools/vision/capture_images.py COM5 none 100
   python tools/vision/capture_images.py COM5 cylinder 100
   python tools/vision/capture_images.py COM5 sphere 100
   python tools/vision/capture_images.py COM5 card 100
   ```

3. Train, then upload `camera_node` again with the new `vision_model.h`:

   ```powershell
   python tools/vision/train.py --data my_photos
   ```

The program keeps one fifth of the photos aside and prints the accuracy on them. Photos taken one after another look alike, so also test with objects the model has never seen.

`my_photos/` is ignored by Git, so your photos are not uploaded by accident.
