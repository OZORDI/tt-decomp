"""texture.py: textures as the console's graphics chip has them in memory, and as the host wants them.

The console keeps a level in tiles of 32 x 32 blocks (a block is 4 x 4 texels of a DXT format, else one texel), in an
order that suits its memory. Every level begins at a multiple of 4096 bytes and has whole tiles; the ones whose shorter
side has 16 texels or less share one tile. A cube has six faces, one after the other. Read from the game's words of a
texture (src/platform/xenon_format.hpp; library code 0x82357E68, 0x82358568) and, for the order of the blocks and the
places in the shared tile, from the description of the chip in the sources of the emulator Xenia (texture_util.cc,
https://github.com/xenia-project/xenia).

The host keeps the rows one after the other, as GetLevelLayout in src/platform/xgraphics.cpp says: rows of a multiple of
32 blocks, the first level at the address of the texture, the others together at the second address, little-endian.
"""

from functools import lru_cache

import numpy as np

# Bits of one texel by data format, 0x82065C68
BITS = [1, 1, 8, 16, 16, 16, 32, 32, 8, 8, 16, 16, 16, 32, 32, 16, 32, 32, 4, 8, 8, 64, 32, 32, 16, 32, 64, 16, 32, 64, 16, 32,
        64, 32, 64, 128, 32, 64, 128, 8, 16, 16, 32, 8, 8, 16, 16, 16, 32, 8, 32, 4, 8, 8, 32, 32, 32, 96, 4, 4, 4, 4, 32, 32]
COMPRESSED = {18, 19, 20, 49, 51, 52, 53, 58, 59, 60, 61}
NAMES = {2: "R8", 6: "RGBA8", 18: "BC1", 19: "BC2", 20: "BC3", 49: "BC5"}


def bits(word, first, count):
    return word >> first & (1 << count) - 1


class Texture:
    def __init__(self, words):
        """words: the six words from +0x10 of a D3DResource"""
        self.words = list(words)
        w0, w1, w2, w3, w4, w5 = words
        self.format, self.endian = bits(w1, 0, 6), bits(w1, 6, 2)
        self.tiled, self.dimension, self.packed = bits(w0, 31, 1), bits(w5, 9, 2), bits(w5, 11, 1)
        self.width, self.height, self.depth = bits(w2, 0, 13) + 1, bits(w2, 13, 13) + 1, 1
        if self.dimension == 2:
            self.width, self.height, self.depth = bits(w2, 0, 11) + 1, bits(w2, 11, 11) + 1, bits(w2, 22, 10) + 1
        self.levels, self.faces = bits(w4, 6, 4) + 1, 6 if self.dimension == 3 else 1
        self.pitch = bits(w0, 22, 9) * 32
        self.address, self.mip_address = w1 & 0xFFFFF000, w5 & 0xFFFFF000
        self.edge = 4 if self.format in COMPRESSED else 1
        self.block = max(BITS[self.format] * self.edge * self.edge // 8, 1)

    def blocks(self, level):
        """Width and height of a level in blocks."""
        return tuple((max(n >> level, 1) + self.edge - 1) // self.edge for n in (self.width, self.height))

    @property
    def packed_level(self):
        """The first level in the shared tile."""
        if not self.packed:
            return 99
        return max((min(self.width, self.height) - 1).bit_length() - 4, 0)

    def packed_place(self, level):
        """Where a level is in the shared tile, in blocks."""
        w, h = (self.width - 1).bit_length(), (self.height - 1).bit_length()
        base = self.packed_level
        n = level - base
        if n < 3:
            x, y = (0, 16 >> n) if w > h else (16 >> n, 0)
        elif w > h:
            x, y = (1 << w - base) >> n - 2, 0
        else:
            x, y = 0, (1 << h - base) >> n - 2
        return x // self.edge, y // self.edge

    def packed_slice(self, level):
        """The first slice of a level in the shared tile of a volume."""
        n = level - self.packed_level
        if self.depth == 1 or n < 3:
            return 0
        if (1 << max((self.width - 1).bit_length(), (self.height - 1).bit_length()) - self.packed_level) >> n - 2 >= 4:
            return 0
        return max((self.depth - 1).bit_length() - n, 1) * 4

    def stored_slices(self, level):
        """Slices of a level with those that fill its tiles."""
        if self.dimension != 2:
            return 1
        return (max(1 << (self.depth - 1).bit_length() >> min(level, self.packed_level), 1) + 3) // 4 * 4 if level else (self.depth + 3) // 4 * 4

    def slices(self, level):
        return max(self.depth >> level, 1)

    def console(self):
        """[(level, face, address, blocks in a row, rows, x, y)]: where the console has each level; the size of one face."""
        out = []
        offset = 0
        for level in range(self.levels):
            stored = min(level, self.packed_level)
            if level == 0:
                w, h = self.pitch // self.edge, self.blocks(0)[1]
                start = 0
            else:
                w, h = ((max(1 << (n - 1).bit_length() >> stored, 1) + self.edge - 1) // self.edge
                        for n in (self.width, self.height))
                start = offset
            w, h = (w + 31) // 32 * 32, (h + 31) // 32 * 32
            size = (w * h * self.stored_slices(level) * self.block + 4095) // 4096 * 4096
            x, y = self.packed_place(level) if level >= self.packed_level else (0, 0)
            # A texture of up to 16 texels has its levels in the tile of the first one, and may have no second address.
            alone = level != 0 and not (self.packed_level == 0 and self.mip_address == 0)
            base = self.mip_address if alone else self.address
            for face in range(self.faces):
                out.append((level, face, base + start + face * size, w, h, x, y))
            if level != 0 and level != self.packed_level and level < self.packed_level:
                offset += size * self.faces
        return out

    def host(self):
        """[(level, face, offset, bytes in a row, rows)] and the size of the first level and of the others."""
        out, offset, sizes = [], 0, [0, 0]
        for level in range(self.levels):
            w, h = self.blocks(level)
            row = (w + 31) // 32 * 32 * self.block
            face_size = (row * h + 15) // 16 * 16
            if level == 1:
                offset = 0
            layers = self.slices(level) if self.dimension == 2 else self.faces
            for face in range(layers):
                out.append((level, face, offset + face * face_size, row, h))
            offset += face_size * layers
            sizes[level != 0] = offset
        return out, sizes

    def read(self, memory):
        """memory(address, size) -> bytes. Returns {(level, face or slice): rows of blocks, little-endian}"""
        if self.dimension == 2:
            return self._read_volume(memory)
        out = {}
        for level, face, address, w, h, x, y in self.console():
            data = np.frombuffer(memory(address, w * h * self.block), np.uint8)
            data = swap(data, self.endian).reshape(-1, self.block)
            if self.tiled:
                data = data[order(w, h, self.block)]
            wide, high = self.blocks(level)
            data = data.reshape(h, w, self.block)[y:y + high, x:x + wide]
            if data.shape[:2] != (high, wide):
                raise ValueError(f"level {level} does not fit into its tile")
            out[level, face] = data
        return out

    def _read_volume(self, memory):
        out = {}
        for level, _, address, w, h, x, y in self.console():
            deep = self.stored_slices(level)
            data = np.frombuffer(memory(address, w * h * deep * self.block), np.uint8)
            data = swap(data, self.endian).reshape(-1, self.block)
            if self.tiled:
                data = data[volume_order(w, h, deep, self.block)]
            wide, high = self.blocks(level)
            z = self.packed_slice(level)
            data = data.reshape(deep, h, w, self.block)[z:z + self.slices(level), y:y + high, x:x + wide]
            if data.shape[:3] != (self.slices(level), high, wide):
                raise ValueError(f"level {level} does not fit into its tile")
            for z in range(self.slices(level)):
                out[level, z] = data[z]
        return out

    def write(self, levels):
        """The two pieces of memory of the host."""
        places, sizes = self.host()
        pieces = [np.zeros(sizes[0], np.uint8), np.zeros(sizes[1], np.uint8)]
        for level, face, offset, row, rows in places:
            data = levels[level, face]
            piece = pieces[level != 0][offset:offset + row * rows].reshape(rows, row)
            piece[:, :data.shape[1] * self.block] = data.reshape(rows, -1)
        return [p.tobytes() for p in pieces]


def swap(data, endian):
    if endian == 0:
        return data
    if endian == 1:                                             # bytes in 16 bits
        return data.reshape(-1, 2)[:, ::-1].reshape(-1)
    if endian == 2:                                             # bytes in 32 bits
        return data.reshape(-1, 4)[:, ::-1].reshape(-1)
    return data.reshape(-1, 4)[:, [2, 3, 0, 1]].reshape(-1)     # halves in 32 bits


@lru_cache(maxsize=64)
def order(wide, high, block):
    """For every block of a level with whole tiles, row by row: its number in the console's memory."""
    y, x = np.mgrid[0:high, 0:wide].astype(np.int64)
    log = block.bit_length() - 1
    macro = (x >> 5) + (y >> 5) * (wide >> 5) << log + 7
    micro = (x & 7) + ((y & 6) << 2) << log
    offset = macro + ((micro & ~15) << 1) + (micro & 15) + ((y & 8) << 3 + log) + ((y & 1) << 4)
    address = ((offset & ~511) << 3) + ((offset & 448) << 2) + (offset & 63) + ((y & 16) << 7) + ((((y & 8) >> 2) + (x >> 3) & 3) << 6)
    return (address >> log).reshape(-1)


@lru_cache(maxsize=8)
def volume_order(wide, high, deep, block):
    """The same for a volume, whose tiles are 32 x 16 x 4 blocks (Tiled3D in texture_address.h of Xenia)."""
    z, y, x = np.mgrid[0:deep, 0:high, 0:wide].astype(np.int64)
    log = block.bit_length() - 1
    outer = ((z >> 2) * (high >> 4) + (y >> 4)) * (wide >> 5) + (x >> 5) << 7
    inner = (z & 3) << 5 | (y >> 1 & 3) << 3 | x & 7
    offset = (outer | inner) << log
    bank = (y >> 3 ^ z >> 2) & 1
    pipe = (x >> 3 & 3) ^ bank << 1
    address = (y & 1) << 4 | pipe << 6 | bank << 11 | offset & 15 | (offset >> 4 & 1) << 5 | (offset >> 5 & 7) << 8 | offset >> 8 << 12
    return (address >> log).reshape(-1)


def dds(texture, levels, level=0, face=0):
    """A picture of one level as a .dds file, to look at."""
    import struct
    w, h = max(texture.width >> level, 1), max(texture.height >> level, 1)
    code = {18: b"DXT1", 19: b"DXT3", 20: b"DXT5", 49: b"ATI2"}[texture.format]
    data = levels[level, face].tobytes()
    head = struct.pack("<4s7I44x", b"DDS ", 124, 0x81007, h, w, len(data), 0, 1)
    return head + struct.pack("<2I4s5I", 32, 4, code, 0, 0, 0, 0, 0) + struct.pack("<5I", 0x1000, 0, 0, 0, 0) + data
