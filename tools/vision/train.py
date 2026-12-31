"""Train the grasp-object classifier and export it as C code.

  python tools/vision/train.py                    train on generated shapes (default)
  python tools/vision/train.py --data my_photos   train on real photos

Real photos: 96x96 grayscale .pgm files, as saved by capture_images.py, in
  my_photos/none/  my_photos/cylinder/  my_photos/sphere/  my_photos/card/

Needs only numpy. Writes src/vision/vision_model.h. With generated shapes it also
writes tests/data/vision_testset.bin (images never used for training), which the C
test reads to prove that the C code gives the same answers.
"""
import argparse, os, sys
import numpy as np

CLASSES = ["none", "cylinder", "sphere", "card"]
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
F1, F2 = 8, 16                      # filters in the two convolution layers


def draw(rng, cls):
    """One SYNTHETIC 96x96 picture."""
    y, x = np.mgrid[0:96, 0:96].astype(np.float32)
    tilt = rng.choice([0, .1, .5])                                     # even or uneven light
    img = rng.uniform(40, 200) + rng.uniform(-tilt, tilt) * (x - 48) + rng.uniform(-tilt, tilt) * (y - 48)
    if rng.random() < .4:                                             # faint regular texture (cloth, table)
        img += rng.uniform(1, 8) * np.sin(x * rng.uniform(-1.6, 1.6) + y * rng.uniform(-1.6, 1.6))
    if rng.random() < .3:
        img += (x * rng.integers(1, 9) + y * rng.integers(1, 15)) % rng.integers(3, 9)
    if cls:
        cx, cy = rng.uniform(36, 60, 2)
        a = rng.uniform(-.25, .25)
        u, v = (x - cx) * np.cos(a) + (y - cy) * np.sin(a), -(x - cx) * np.sin(a) + (y - cy) * np.cos(a)
        tone = rng.uniform(45, 100) * rng.choice([-1, 1])
        if cls == 1:                # tall, shaded across its width
            w, h = rng.uniform(9, 15), rng.uniform(30, 42)
            m, shade = (abs(u) < w) & (abs(v) < h), 1 - .5 * (u / w) ** 2
        elif cls == 2:              # round, shaded from the centre
            r = rng.uniform(17, 32)
            d = (u * u + v * v) / (r * r)
            m, shade = d < 1, 1 - .5 * d
        else:                       # wide and flat, no shading
            w, h = rng.uniform(27, 40), rng.uniform(9, 17)
            m, shade = (abs(u) < w) & (abs(v) < h), 1.0
        img = np.where(m, img + tone * shade, img)
    return np.clip(img + rng.normal(0, rng.choice([.2, 1, 4, 9]), img.shape), 0, 255).astype(np.uint8)


def read_pgm(path):
    with open(path, "rb") as f:
        if f.readline().strip() != b"P5" or f.readline().split() != [b"96", b"96"] or f.readline().strip() != b"255":
            sys.exit(f"{path}: expected a 96x96 binary PGM file")
        return np.frombuffer(f.read(96 * 96), np.uint8).reshape(96, 96)


def prepare(imgs):
    """Must match vision_classify(): 4x4 averaging, then zero mean and unit spread."""
    a = np.asarray(imgs, np.float32).reshape(-1, 24, 4, 24, 4).mean((2, 4))
    a -= a.mean((1, 2), keepdims=True)
    return (a / np.maximum(a.std((1, 2), keepdims=True), 4.0))[..., None]


def patches(x):                     # 3x3 windows, stride 2 -> (n, h, w, 9*c)
    v = np.lib.stride_tricks.sliding_window_view(x, (3, 3), axis=(1, 2))[:, ::2, ::2]
    return v.transpose(0, 1, 2, 4, 5, 3).reshape(*v.shape[:3], -1)


def forward(p, x):
    a = patches(x);  z1 = np.maximum(a @ p[0] + p[1], 0)
    b = patches(z1); z2 = np.maximum(b @ p[2] + p[3], 0)
    f = z2.reshape(len(x), -1)
    return f @ p[4] + p[5], (a, z1, b, z2, f)


def gradients(p, x, y):
    out, (a, z1, b, z2, f) = forward(p, x)
    pr = np.exp(out - out.max(1, keepdims=True)); pr /= pr.sum(1, keepdims=True)
    d = pr.copy(); d[np.arange(len(y)), y] -= 1; d /= len(y)
    g4, g5 = f.T @ d, d.sum(0)
    d2 = (d @ p[4].T).reshape(z2.shape) * (z2 > 0)
    g2, g3 = np.tensordot(b, d2, ((0, 1, 2), (0, 1, 2))), d2.sum((0, 1, 2))
    back = (d2 @ p[2].T).reshape(*d2.shape[:3], 3, 3, F1)
    d1 = np.zeros_like(z1)
    for i in range(3):
        for j in range(3):
            d1[:, i:i + 2 * back.shape[1]:2, j:j + 2 * back.shape[2]:2] += back[:, :, :, i, j]
    d1 *= z1 > 0
    return [np.tensordot(a, d1, ((0, 1, 2), (0, 1, 2))), d1.sum((0, 1, 2)), g2, g3, g4, g5]


def train(x, y, rng, epochs):
    he = lambda i, o: rng.normal(0, np.sqrt(2 / i), (i, o)).astype(np.float32)
    p = [he(9, F1), np.zeros(F1, np.float32), he(9 * F1, F2), np.zeros(F2, np.float32),
         he(25 * F2, 4), np.zeros(4, np.float32)]
    m, v, t = [np.zeros_like(q) for q in p], [np.zeros_like(q) for q in p], 0
    for e in range(epochs):
        order = rng.permutation(len(x))
        lr = 2e-3 * (1 - e / epochs) + 1e-4
        for s in range(0, len(x), 64):
            i = order[s:s + 64]; t += 1
            for k, g in enumerate(gradients(p, x[i], y[i])):
                m[k] = .9 * m[k] + .1 * g; v[k] = .999 * v[k] + .001 * g * g
                p[k] -= (lr * (m[k] / (1 - .9 ** t)) / (np.sqrt(v[k] / (1 - .999 ** t)) + 1e-7)).astype(np.float32)
    return p


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", help="folder with one sub-folder of .pgm photos per class")
    ap.add_argument("--epochs", type=int, default=14)
    a = ap.parse_args()
    rng = np.random.default_rng(7)
    if a.data:
        imgs, y = [], []
        for c, name in enumerate(CLASSES):
            d = os.path.join(a.data, name)
            files = sorted(f for f in os.listdir(d) if f.endswith(".pgm")) if os.path.isdir(d) else []
            if len(files) < 20: sys.exit(f"{d}: found {len(files)} photos, need at least 20 (100 or more is better)")
            imgs += [read_pgm(os.path.join(d, f)) for f in files]; y += [c] * len(files)
        imgs, y = np.array(imgs), np.array(y)
        order = rng.permutation(len(y)); cut = len(y) // 5
        te, tr = order[:cut], order[cut:]
        xtr, ytr, xte, yte = imgs[tr], y[tr], imgs[te], y[te]
        xtr, ytr = np.concatenate([xtr, xtr[:, :, ::-1]]), np.concatenate([ytr, ytr])   # mirrored copies
        source = f"REAL PHOTOS from {os.path.basename(os.path.normpath(a.data))}"
        a.epochs *= 3
    else:
        ytr, yte = np.arange(8000) % 4, np.arange(2000) % 4
        xtr, xte = np.array([draw(rng, c) for c in ytr]), np.array([draw(rng, c) for c in yte])
        source = "SYNTHETIC SHAPES (generated, not photographs)"
    p = train(prepare(xtr), ytr, rng, a.epochs)

    q, names = [], ["CONV1_W", "CONV1_B", "CONV2_W", "CONV2_B", "DENSE_W", "DENSE_B"]
    lines = ["/* GENERATED by tools/vision/train.py - do not edit. */", f"/* Trained on: {source} */",
             "#ifndef VISION_MODEL_H", "#define VISION_MODEL_H", "#include <stdint.h>"]
    for name, w in zip(names, p):
        if name.endswith("W"):      # weights are stored as 8-bit integers
            s = float(abs(w).max()) / 127
            i = np.round(w / s).astype(np.int8); q.append(i.astype(np.float32) * np.float32(s))
            lines.append(f"#define {name}_SCALE {s:.9g}f")
            lines.append(f"static const int8_t {name}[{i.size}] = {{" + ",".join(map(str, i.ravel())) + "};")
        else:
            q.append(w); lines.append(f"static const float {name}[{w.size}] = {{" + ",".join(f"{b:.9g}f" if ("." in f"{b:.9g}" or "e" in f"{b:.9g}") else f"{b:.9g}.0f" for b in w) + "};")
    pred = forward(q, prepare(xte))[0].argmax(1)
    acc = (pred == yte).mean()
    lines.insert(2, f"/* Accuracy on {len(yte)} images not used for training: {acc * 100:.2f} % */")
    with open(os.path.join(ROOT, "src", "vision", "vision_model.h"), "w", newline="\n") as f:
        f.write("\n".join(lines + ["#endif", ""]))
    print("Trained on:", source)
    print(f"Accuracy on {len(yte)} unseen images: {acc * 100:.2f} %   (rows = true class)")
    for c, name in enumerate(CLASSES):
        print(f"  {name:9s}", " ".join(f"{int(((yte == c) & (pred == k)).sum()):5d}" for k in range(4)))
    if not a.data:                  # 48 images: true class, Python's answer, pixels
        with open(os.path.join(ROOT, "tests", "data", "vision_testset.bin"), "wb") as f:
            for i in range(48): f.write(bytes([yte[i], pred[i]]) + xte[i].tobytes())


if __name__ == "__main__":
    main()
