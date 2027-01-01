# writes assets/wakesim.ico
import math, struct, zlib, os

def png(size):
    rows = []
    c = (size - 1) / 2.0
    bg = (0x12, 0x13, 0x16)
    for y in range(size):
        row = bytearray([0])
        for x in range(size):
            # rounded mask
            dx, dy = abs(x - c) / (size / 2), abs(y - c) / (size / 2)
            k = 0.28
            qx, qy = max(dx - (1 - k), 0), max(dy - (1 - k), 0)
            inside = math.hypot(qx, qy) / k
            a_bg = max(0.0, min(1.0, (1.0 - inside) * size / 3))
            # two-armed spiral
            px, py = (x - c) / (size / 2), (c - y) / (size / 2)
            r = math.hypot(px, py)
            th = math.atan2(py, px)
            arm = 0.0
            if 0.06 < r < 0.82:
                phase = (math.log(r) * 2.2 - th) / math.pi  # two arms per turn
                d = abs(((phase % 1.0) + 1.0) % 1.0 - 0.5)
                width = 0.14 + 0.10 * r
                arm = max(0.0, min(1.0, (width - d) * size * 0.25))
                arm *= min(1.0, (0.82 - r) * size * 0.2)
            # blue to red
            t = min(1.0, r / 0.8)
            col = (int(0x3a + (0xff - 0x3a) * t), int(0x6d + (0x4d - 0x6d) * t), int(0xff + (0x4d - 0xff) * t))
            rgb = [int(bg[i] * (1 - arm) + col[i] * arm) for i in range(3)]
            row += bytes(rgb + [int(255 * a_bg)])
        rows.append(bytes(row))
    raw = b"".join(rows)
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))

sizes = [16, 24, 32, 48, 64, 128, 256]
images = [png(s) for s in sizes]
out = struct.pack("<HHH", 0, 1, len(sizes))
offset = 6 + 16 * len(sizes)
for s, img in zip(sizes, images):
    out += struct.pack("<BBBBHHII", s % 256, s % 256, 0, 0, 1, 32, len(img), offset)
    offset += len(img)
out += b"".join(images)
path = os.path.join(os.path.dirname(__file__), "..", "assets", "wakesim.ico")
with open(path, "wb") as f:
    f.write(out)
print("wrote", os.path.normpath(path), len(out), "bytes")
