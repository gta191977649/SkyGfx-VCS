"""Compare the local Fort Baxter light groups with SLUS_215.90 GAME.DTZ.

Print matches for an optional local SkyGfx.lights file. No game writes.
"""
import collections
import pathlib
import re
import struct
import sys
import zlib


def lights(path):
    raw = zlib.decompress(path.read_bytes())
    count, start = struct.unpack_from("<II", raw, 0x54)
    if raw[:4] != struct.pack("<I", 0x47544147) or start + count * 64 > len(raw):
        raise ValueError("Unexpected resource image")
    for i in range(count):
        off = start + i * 64
        if raw[off + 20] == 0:
            yield (struct.unpack_from("<fff", raw, off),
                   struct.unpack_from("<fff", raw, off + 24), raw[off + 16:off + 19])


def groups(path):
    by_model = collections.defaultdict(list)
    for line in path.read_text(errors="replace").splitlines():
        fields = re.split(r"[,\s]+", line.strip())
        if len(fields) < 20 or fields[8] != "0" or fields[9].lower() != '"coronastar"':
            continue
        pos = tuple(map(float, fields[1:4]))
        rgb = bytes(map(int, fields[4:7]))
        dims = tuple(map(float, fields[11:14]))
        by_model[int(fields[0]), dims, rgb].append(pos)
    return by_model


def match(dtz, ide):
    source = list(lights(dtz))
    for (model, dims, rgb), positions in groups(ide).items():
        if len(positions) < 3 or dims[1] <= 0:
            continue
        # Local origins differ between model exports. Require a unique,
        # ordered group with identical radii, size, colour and relative
        # positions at the three-decimal precision of the IDE coordinates.
        candidates = []
        for i in range(len(source) - len(positions) + 1):
            group = source[i:i + len(positions)]
            if any(d != dims or col != group[0][2] for _, d, col in group):
                continue
            delta = [[a - b for a, b in zip(pos, ref[0])]
                     for pos, ref in zip(positions, group)]
            if all(max(v) - min(v) <= .001 for v in zip(*delta)):
                candidates.append(group[0][2])
        if len(candidates) == 1 and candidates[0] != rgb:
            for pos in positions:
                print(model, *pos, dims[1], rgb.hex(), candidates[0].hex())


if __name__ == "__main__":
    match(pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]))
