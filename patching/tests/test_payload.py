# SPDX-License-Identifier: GPL-3.0-only
"""Sanitized host checks for native payload contracts."""

import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


@unittest.skipUnless(shutil.which("cc"), "Host C compiler is required")
class PayloadTests(unittest.TestCase):
    def test_native_contracts(self):
        root = Path(__file__).resolve().parents[2]
        with tempfile.TemporaryDirectory(prefix="payload-test-") as temporary:
            directory = Path(temporary)
            for name in (
                "media_menus",
                "ui_visibility",
                "rvx_compression",
                "store",
                "osos_handoff",
                "storage",
                "reprise_directory",
                "music_location",
                "memory",
                "recovery",
                "panic_backlight",
                "rvx_crash",
                "rvx_push",
                "menu_rows",
                "rvx_rows",
                "fonts",
            ):
                with self.subTest(fixture=name):
                    executable = directory / name
                    subprocess.run(
                        [
                            "cc",
                            "-std=c11",
                            "-Wall",
                            "-Wextra",
                            "-Werror",
                            "-fsanitize=address,undefined",
                            "-g",
                            "-I",
                            str(root / "payload"),
                            "-I",
                            str(Path(__file__).parent / "fixtures" / "include"),
                            str(Path(__file__).parent / "fixtures" / f"{name}.c"),
                            "-o",
                            str(executable),
                            "-lm",
                        ],
                        check=True,
                    )
                    subprocess.run([str(executable)], check=True)

    def test_row_types_registered_with_the_ui(self):
        # No fixture compiles menus.c. Without this call the row types 32 and
        # 33 have no templates, and the rows that use them draw blank.
        source = (
            Path(__file__).resolve().parents[2] / "payload/rvx/menus.c"
        ).read_text()
        body = source.split("\nvoid cfw_rvx_register_ui(void *bank)\n{\n")[1]
        self.assertIn("\n    rvx_rows_register();\n", body.split("\n}\n")[0])
