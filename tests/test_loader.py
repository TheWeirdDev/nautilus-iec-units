"""Tests for the nautilus-python loader shim.

Usage: python3 -I test_loader.py <loader.py> <module.so>
"""

from __future__ import annotations

import importlib.util
import os
import subprocess
import sys
import unittest
from pathlib import Path

LOADER: Path
MODULE: Path

_CHILD = """
import importlib.util, sys
spec = importlib.util.spec_from_file_location("loader", sys.argv[1])
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
print(module.ACTIVATION_RESULT)
"""


def run_loader(env_overrides: dict[str, str | None]) -> int:
    """Import the loader in a fresh interpreter so each case starts clean."""
    env = dict(os.environ)
    for key, value in env_overrides.items():
        if value is None:
            env.pop(key, None)
        else:
            env[key] = value
    proc = subprocess.run(
        [sys.executable, "-I", "-c", _CHILD, str(LOADER)],
        env=env,
        capture_output=True,
        text=True,
        check=True,
        timeout=60,
    )
    return int(proc.stdout.strip().splitlines()[-1])


class LoaderTest(unittest.TestCase):
    def test_activates_module(self) -> None:
        result = run_loader(
            {"NAUTILUS_IEC_UNITS_LIB": str(MODULE), "NAUTILUS_IEC_UNITS": None}
        )
        self.assertEqual(result, 1)

    def test_respects_feature_flag(self) -> None:
        result = run_loader(
            {"NAUTILUS_IEC_UNITS_LIB": str(MODULE), "NAUTILUS_IEC_UNITS": "off"}
        )
        self.assertEqual(result, 0)

    def test_missing_library_reports_error(self) -> None:
        missing = MODULE.parent / "does-not-exist.so"
        result = run_loader({"NAUTILUS_IEC_UNITS_LIB": str(missing)})
        self.assertEqual(result, -1)

    def test_library_path_override(self) -> None:
        spec = importlib.util.spec_from_file_location("loader_probe", LOADER)
        assert spec is not None and spec.loader is not None
        module = importlib.util.module_from_spec(spec)
        previous = os.environ.get("NAUTILUS_IEC_UNITS_LIB")
        os.environ["NAUTILUS_IEC_UNITS_LIB"] = str(MODULE)
        try:
            spec.loader.exec_module(module)
            self.assertEqual(module.library_path(), MODULE)
        finally:
            if previous is None:
                os.environ.pop("NAUTILUS_IEC_UNITS_LIB", None)
            else:
                os.environ["NAUTILUS_IEC_UNITS_LIB"] = previous


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit("usage: test_loader.py <loader.py> <module.so>")
    LOADER = Path(sys.argv[1]).resolve()
    MODULE = Path(sys.argv[2]).resolve()
    unittest.main(argv=sys.argv[:1] + sys.argv[3:])
