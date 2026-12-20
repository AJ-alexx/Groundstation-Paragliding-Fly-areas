import gzip
import importlib.util
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("pack_group_images", ROOT / "tools/pack_group_images.py")
pack = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pack)


class PackedImagesTest(unittest.TestCase):
    def test_packed_images_are_current_and_expand_to_the_raw_pixels(self):
        # The packed bytes depend on the zlib that produced them, so the check
        # is on the content: every raw image, expanded, pixel for pixel.
        text = pack.OUTPUT.read_text(encoding="ascii")
        raw = pack.raw_images()
        found = re.findall(r"static const uint8_t (k\w+Image)Gz\[(\d+)\] = \{([^}]*)\};", text)
        self.assertEqual([name for name, _, _ in found], list(raw), "run tools/pack_group_images.py")
        for name, size, body in found:
            packed = bytes(int(value, 16) for value in re.findall(r"0x([0-9a-f]{2})", body))
            self.assertEqual(len(packed), int(size))
            # Bounds of the firmware's inflater (inflateMapGzip).
            self.assertLessEqual(len(packed), 262144)
            self.assertEqual(gzip.decompress(packed), raw[name], name)

    def test_firmware_links_only_the_packed_images(self):
        source = (ROOT / "components/bdgs/display/display_gs.cpp").read_text(encoding="utf-8")
        self.assertIn('#include "packed_images.inc"', source)
        self.assertNotRegex(source, r'#include "\w+_image\.inc"')
        for name in pack.raw_images():
            self.assertIn(f"PACKED_IMAGE({name})", source, name)


if __name__ == "__main__":
    unittest.main()
