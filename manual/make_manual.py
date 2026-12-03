"""Turns the recorded frames into animated PNGs and puts them inside one HTML file.

Usage: python make_manual.py <frames folder> <output folder>
Writes manual.html (one file, for the download) and github/ (README.md and its pictures).
"""
import base64
import pathlib
import struct
import sys
import zlib

WIDTH, HEIGHT = 640, 360
STRIDE = WIDTH * 4
FRAME = STRIDE * HEIGHT
FRAMES_PER_SECOND = 15


def chunk(kind, data):
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))


def to_rgba(bgra):
    out = bytearray(bgra)
    out[0::4], out[2::4] = bgra[2::4], bgra[0::4]
    out[3::4] = b'\xff' * (len(bgra) // 4)
    return bytes(out)


def changed_box(before, now):
    rows = [y for y in range(HEIGHT) if before[y * STRIDE:(y + 1) * STRIDE] != now[y * STRIDE:(y + 1) * STRIDE]]
    if not rows:
        return 0, 0, 1, 1
    left, right = WIDTH, 0
    for y in rows:
        a = before[y * STRIDE:(y + 1) * STRIDE]
        b = now[y * STRIDE:(y + 1) * STRIDE]
        first = next(x for x in range(WIDTH) if a[x * 4:x * 4 + 4] != b[x * 4:x * 4 + 4])
        last = next(x for x in range(WIDTH - 1, -1, -1) if a[x * 4:x * 4 + 4] != b[x * 4:x * 4 + 4])
        left, right = min(left, first), max(right, last + 1)
    return left, rows[0], right - left, rows[-1] + 1 - rows[0]


def scanlines(before, now, box):
    """Pixels inside the box; unchanged ones are left see-through so they compress well."""
    x, y, w, h = box
    out = bytearray()
    for row in range(y, y + h):
        start = row * STRIDE + x * 4
        line = bytearray(now[start:start + w * 4])
        if before is not None:
            old = before[start:start + w * 4]
            for i in range(0, w * 4, 4):
                if line[i:i + 4] == old[i:i + 4]:
                    line[i:i + 4] = b'\0\0\0\0'
        out += b'\0' + line
    return zlib.compress(bytes(out), 9)


def animation(frames):
    png = bytearray(b'\x89PNG\r\n\x1a\n')
    png += chunk(b'IHDR', struct.pack('>IIBBBBB', WIDTH, HEIGHT, 8, 6, 0, 0, 0))
    if len(frames) > 1:
        png += chunk(b'acTL', struct.pack('>II', len(frames), 0))
    sequence = 0
    before = None
    for index, now in enumerate(frames):
        box = (0, 0, WIDTH, HEIGHT) if before is None else changed_box(before, now)
        if len(frames) > 1:
            x, y, w, h = box
            blend = 0 if before is None else 1
            png += chunk(b'fcTL', struct.pack('>IIIIIHHBB', sequence, w, h, x, y, 1, FRAMES_PER_SECOND, 0, blend))
            sequence += 1
        data = scanlines(before, now, box)
        if index == 0:
            png += chunk(b'IDAT', data)
        else:
            png += chunk(b'fdAT', struct.pack('>I', sequence) + data)
            sequence += 1
        before = now
    png += chunk(b'IEND', b'')
    return bytes(png)


def main():
    folder, dist = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    output = dist / 'manual.html'
    page = dist / 'github'
    (page / 'images').mkdir(parents=True, exist_ok=True)
    readme = (pathlib.Path(__file__).parent / 'template.md').read_text(encoding='utf-8')
    html = (pathlib.Path(__file__).parent / 'template.html').read_text(encoding='utf-8')
    for name in ['intro', 'roll', 'build', 'move', 'destroy', 'plow', 'kinds']:
        raw = (folder / f'{name}.raw').read_bytes()
        frames = [to_rgba(raw[i:i + FRAME]) for i in range(0, len(raw), FRAME)]
        picture = animation(frames)
        (folder / f'{name}.png').write_bytes(picture)
        (page / 'images' / f'{name}.png').write_bytes(picture)
        assert f'images/{name}.png' in readme, name
        marker = '{{' + name + '}}'
        assert marker in html, marker
        html = html.replace(marker, 'data:image/png;base64,' + base64.b64encode(picture).decode())
        print(f'{name}: {len(frames)} frames, {len(picture) // 1024} KB')
    icon = (pathlib.Path(__file__).parent.parent / 'res' / 'app.ico').read_bytes()
    html = html.replace('{{icon}}', 'data:image/x-icon;base64,' + base64.b64encode(icon).decode())
    assert '{{' not in html
    # The last picture inside the .ico is its largest one, stored as PNG.
    count = struct.unpack('<H', icon[4:6])[0]
    size, offset = struct.unpack('<II', icon[6 + 16 * (count - 1) + 8:6 + 16 * count])
    (page / 'images' / 'icon.png').write_bytes(icon[offset:offset + size])
    (page / 'README.md').write_text(readme, encoding='utf-8', newline='\n')
    output.write_text(html, encoding='utf-8')
    print(f'{output.name}: {output.stat().st_size // 1024} KB')


if __name__ == '__main__':
    main()
