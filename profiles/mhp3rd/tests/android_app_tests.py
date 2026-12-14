"""Exercise the Android app entry point with host-side SDL and asset shims."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

BINARY = Path(sys.argv.pop(1)).resolve()
FONT = b"font fixture bytes"


class AndroidAppTests(unittest.TestCase):
    def run_scenario(self, scenario, check, prepare=None, expected=37):
        with tempfile.TemporaryDirectory(prefix="yakumo-android-app-") as temp:
            storage = Path(temp)
            if prepare:
                prepare(storage)
            result = subprocess.run(
                [str(BINARY), scenario, str(storage)],
                capture_output=True,
                text=True,
                encoding="utf-8",
                timeout=5,
            )
            self.assertEqual(result.returncode, expected, result.stdout + result.stderr)
            self.assertEqual(result.stderr, "")
            check(storage)

    def test_missing_android_storage(self):
        result = subprocess.run([str(BINARY), "no_storage"], capture_output=True,
                                text=True, encoding="utf-8", timeout=5)
        self.assertEqual(result.returncode, 37, result.stdout + result.stderr)
        self.assertEqual(result.stderr, "")

    def test_missing_asset(self):
        def check(storage):
            self.assertEqual((storage / "yakumo-previous.log").read_bytes(), b"old log")
            self.assertTrue((storage / "bundled" / "resource-marker").is_file())
            self.assertFalse(list((storage / "bundled" / "fonts").glob("*")))

        self.run_scenario("no_asset", check,
                          lambda storage: (storage / "yakumo.log").write_bytes(b"old log"))

    def test_asset_is_unpacked(self):
        def check(storage):
            self.assertEqual((storage / "yakumo-previous.log").read_bytes(), b"old log")
            self.assertEqual((storage / "bundled" / "fonts" / "NotoSansCJKjp-Regular.otf").read_bytes(), FONT)
            self.assertEqual((storage / "bundled" / "resource-marker").read_text(),
                             str(storage / "bundled"))

        self.run_scenario("extract", check,
                          lambda storage: (storage / "yakumo.log").write_bytes(b"old log"))

    def test_existing_asset_skips_reload(self):
        def prepare(storage):
            target = storage / "bundled" / "fonts" / "NotoSansCJKjp-Regular.otf"
            target.parent.mkdir(parents=True)
            target.write_bytes(FONT)

        def check(storage):
            self.assertEqual((storage / "bundled" / "fonts" / "NotoSansCJKjp-Regular.otf").read_bytes(), FONT)

        self.run_scenario("existing", check, prepare)

    def test_asset_load_failure(self):
        def check(storage):
            self.assertTrue((storage / "bundled" / "resource-marker").is_file())
            self.assertFalse(list((storage / "bundled" / "fonts").glob("*")))

        self.run_scenario("load_error", check)

    def test_thread_creation_failure(self):
        def check(storage):
            self.assertIn("cannot start the game thread", (storage / "yakumo.log").read_text())

        self.run_scenario("thread_failure", check, expected=1)

    def test_game_return_code(self):
        self.run_scenario("game_failure", lambda storage: None, expected=23)


if __name__ == "__main__":
    unittest.main()