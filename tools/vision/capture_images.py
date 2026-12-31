"""Save training photos from the ESP32-CAM.

  python -m pip install pyserial
  python tools/vision/capture_images.py COM5 cylinder 100

Upload the camera_node firmware first. Move the object a little between photos.
Photos go to my_photos/<class>/ and are used by train.py --data my_photos.
"""
import os, sys, time

CLASSES = ["none", "cylinder", "sphere", "card"]


def main():
    if len(sys.argv) != 4 or sys.argv[2] not in CLASSES:
        sys.exit(__doc__ + "\nClasses: " + ", ".join(CLASSES))
    import serial
    port, cls, count = sys.argv[1], sys.argv[2], int(sys.argv[3])
    folder = os.path.join("my_photos", cls)
    os.makedirs(folder, exist_ok=True)
    s = serial.serial_for_url(port, 115200, timeout=5)
    time.sleep(3)                               # the board restarts when the port opens
    saved = 0
    while saved < count:
        s.reset_input_buffer()
        s.write(b"c")
        if not s.read_until(b"IMG9696\n").endswith(b"IMG9696\n"):
            sys.exit("No answer. Check the port, the wiring and that camera_node is running.")
        pixels = s.read(96 * 96)
        if len(pixels) != 96 * 96:
            print("incomplete photo, trying again"); continue
        with open(os.path.join(folder, f"{int(time.time() * 1000)}.pgm"), "wb") as f:
            f.write(b"P5\n96 96\n255\n" + pixels)
        saved += 1
        print(f"{cls} {saved}/{count}")
        time.sleep(0.5)


if __name__ == "__main__":
    main()
