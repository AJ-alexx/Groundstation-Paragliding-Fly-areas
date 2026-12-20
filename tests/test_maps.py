import subprocess
import tempfile
import unittest
import struct
import zlib
import gzip
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DISPLAY = ROOT / "components/bdgs/display"


class MapTest(unittest.TestCase):
    def test_vector_roads_settlements_gzip_bounds_and_psram_errors(self):
        def varint(value):
            output = bytearray()
            while value >= 128:
                output.append((value & 127) | 128)
                value >>= 7
            return bytes(output + bytes([value]))

        def field(number, value):
            if isinstance(value, int):
                return varint(number << 3) + varint(value)
            return varint((number << 3) | 2) + varint(len(value)) + value

        def point(x, y):
            return b"".join(varint(2*v if v >= 0 else -2*v-1) for v in (x, y))

        def feature(kind, tags, geometry):
            return field(2, bytes(tags)) + field(3, kind) + field(4, geometry)

        def layer(name, features, keys, values):
            return field(3, field(15, 2) + field(1, name.encode()) +
                         b"".join(field(2, f) for f in features) +
                         b"".join(field(3, k.encode()) for k in keys) +
                         b"".join(field(4, field(1, v.encode()) if isinstance(v, str)
                                        else field(5, v)) for v in values) + field(5, 4096))

        road = varint(9) + point(-256, 2048) + varint(10) + point(4608, 0)
        path = varint(9) + point(0, 1024) + varint(10) + point(4096, 0)
        polygon = varint(9) + point(0, 0) + varint(26) + point(4096, 0) + point(0, 4096) + point(-4096, 0) + varint(15)
        data = layer("transportation", [feature(2, [0, 0], road),
                                       feature(2, [0, 1], path),
                                       feature(3, [0, 0], polygon)],
                     ["class"], ["minor", "path"])
        data += layer("building", [feature(3, [], polygon)], [], [])
        data += layer("poi", [feature(1, [], varint(9)+point(100, 100))], [], [])
        values = ["village", "city", "Größerstadt", 1]
        towns = [feature(1, [0, 1, 1, 2, 2, 3], varint(9)+point(2048, 2048))]
        for i in range(12):
            values.extend([f"Dorf {i}", i+10])
            towns.append(feature(1, [0, 0, 1, 4+i*2, 2, 5+i*2], varint(9)+point(256+i*100, 512)))
        data += layer("place", towns, ["class", "name", "rank"], values)
        malformed = layer("transportation", [feature(2, [0, 0], varint(10)+point(1, 1))],
                          ["class"], ["minor"])  # LineTo before MoveTo
        source = ROOT / "host-deps/LunaSVG/plutovg/source"
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            (directory / "esp_heap_caps.h").write_text("""
#pragma once
#include <cassert>
#include <cstdlib>
#include <map>
constexpr int MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2;
extern int allocationLimit, allocationCount;
extern std::map<void*, size_t> pngAllocations;
inline void* heap_caps_malloc(size_t size, int caps) {
    assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (allocationCount++ == allocationLimit) return nullptr;
    void* memory = malloc(size);
    if (memory) pngAllocations[memory] = size;
    return memory;
}
inline void* heap_caps_realloc(void*, size_t, int) { assert(false); return nullptr; }
inline void heap_caps_free(void* memory) {
    if (memory) assert(pngAllocations.erase(memory) == 1);
    free(memory);
}
""")
            binary = directory / "vector"
            subprocess.run([
                "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                *os.environ.get("MAP_TEST_CXXFLAGS", "").split(),
                "-DESP_PLATFORM", "-I", str(directory), "-I", str(DISPLAY), "-I", str(source),
                "-I", str(ROOT / "components/widget_svg"),
                str(ROOT / "tests/map_vector_test.cpp"), str(DISPLAY / "map_vector.cpp"),
                str(ROOT / "components/widget_svg/map_png.cpp"), "-o", str(binary),
            ], check=True)
            fixtures = [directory / name for name in ("tile.pbf", "tile.gz", "malformed.pbf")]
            for path, content in zip(fixtures, (data, gzip.compress(data), malformed)):
                path.write_bytes(content)
            subprocess.run([str(binary), *map(str, fixtures)], check=True, timeout=15)

    def test_projection_cache_privacy_and_bounded_downloads(self):
        source = (DISPLAY / "maps.cpp").read_text()
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            (directory / "maps_runtime.inc").write_text(source[source.index("namespace {"):])
            binary = directory / "maps"
            subprocess.run([
                "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                *os.environ.get("MAP_TEST_CXXFLAGS", "").split(),
                "-I", str(directory), "-I", str(DISPLAY),
                str(ROOT / "tests/maps_test.cpp"),
                *[str(DISPLAY / name) for name in [
                    "display_model.cpp", "forecast_model.cpp",
                    "widget_model.cpp", "ogn_model.cpp", "sites_model.cpp", "sites_db.cpp"]],
                "-o", str(binary),
            ], check=True)
            subprocess.run([str(binary)], check=True, timeout=15)

    def test_png_labels_ink_transparency_and_malformed_images(self):
        source = ROOT / "host-deps/LunaSVG/plutovg/source"
        with tempfile.TemporaryDirectory() as directory:
            directory = Path(directory)
            (directory / "esp_heap_caps.h").write_text("""
#pragma once
#include <cassert>
#include <cstdlib>
#include <map>
constexpr int MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2;
extern int allocationLimit, allocationCount;
extern std::map<void*, size_t> pngAllocations;
inline void* heap_caps_malloc(size_t size, int caps) {
    assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (allocationCount++ == allocationLimit) return nullptr;
    void* memory = malloc(size);
    if (memory) pngAllocations[memory] = size;
    return memory;
}
inline void* heap_caps_realloc(void* memory, size_t size, int caps) {
    assert(caps == (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (allocationCount++ == allocationLimit) return nullptr;
    if (memory) assert(pngAllocations.erase(memory) == 1);
    void* result = realloc(memory, size);
    assert(result);
    pngAllocations[result] = size;
    return result;
}
inline void heap_caps_free(void* memory) {
    if (memory) assert(pngAllocations.erase(memory) == 1);
    free(memory);
}
""")
            def chunk(kind, data):
                return (struct.pack(">I", len(data)) + kind + data +
                        struct.pack(">I", zlib.crc32(kind + data)))
            pixels = bytearray()
            for y in range(256):
                pixels.append(0)
                for x in range(256):
                    if 50 <= x < 100 and 50 <= y < 100:
                        pixels.extend((0, 0, 0, 255))
                    elif x < 20:
                        pixels.extend((0, 0, 0, 0))
                    else:
                        pixels.extend((255, 255, 255, 255))
            png = (b"\x89PNG\r\n\x1a\n" +
                   chunk(b"IHDR", struct.pack(">IIBBBBB", 256, 256, 8, 6, 0, 0, 0)) +
                   chunk(b"IDAT", zlib.compress(pixels)) + chunk(b"IEND", b""))
            fixture = directory / "tile.png"
            fixture.write_bytes(png)
            grayscale = directory / "gray.png"
            grayscale.write_bytes(
                b"\x89PNG\r\n\x1a\n" +
                chunk(b"IHDR", struct.pack(">IIBBBBB", 256, 256, 8, 0, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress((b"\0"+b"\x40"*256)*256)) + chunk(b"IEND", b""))
            rgb16 = directory / "rgb16.png"
            rgb16.write_bytes(
                b"\x89PNG\r\n\x1a\n" +
                chunk(b"IHDR", struct.pack(">IIBBBBB", 256, 256, 16, 2, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress((b"\0"+b"\x40\x80"*256*3)*256)) +
                chunk(b"IEND", b""))
            binary = directory / "png"
            subprocess.run([
                "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                *os.environ.get("MAP_TEST_CXXFLAGS", "").split(),
                "-DESP_PLATFORM", "-I", str(directory), "-I", str(source),
                "-I", str(ROOT / "components/widget_svg"),
                str(ROOT / "tests/map_png_test.cpp"),
                str(ROOT / "components/widget_svg/map_png.cpp"),
                "-o", str(binary),
            ], check=True)
            subprocess.run([str(binary), str(fixture), str(grayscale), str(rgb16)],
                           check=True, timeout=10)
