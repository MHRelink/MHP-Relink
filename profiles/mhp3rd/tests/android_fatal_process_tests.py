"""Bounded host contracts for the real fatal dialog loop and process exit."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

BINARY = Path(sys.argv.pop(1)).resolve()


class FatalProcessTests(unittest.TestCase):
    def test_fatal_exit_and_exports(self):
        for scenario in ('close', 'dialog-fails', 'no-storage', 'empty-storage',
                         'save', 'cancel', 'copy-error', 'retry', 'missing-log'):
            with self.subTest(scenario=scenario), tempfile.TemporaryDirectory(prefix='yakumo-fatal-process-') as temp:
                storage = Path(temp)
                if scenario != 'missing-log':
                    (storage / 'yakumo.log').write_bytes(b'current fatal-process log\n')
                    (storage / 'yakumo-fatal.log').write_bytes(b'older fatal log')
                result = subprocess.run([str(BINARY), scenario, str(storage)],
                                        capture_output=True, text=True, encoding='utf-8', timeout=5)
                self.assertEqual(result.returncode, 37, result.stdout + result.stderr)
                self.assertEqual(result.stderr, '')
                self.assertIn('[fatal] Synthetic fatal explanation', result.stdout)
                expected_dialogs = 3 if scenario == 'retry' else 2 if scenario in ('save', 'cancel', 'copy-error') else 1
                self.assertEqual(result.stdout.count('DIALOG '), expected_dialogs)
                self.assertIn('DIALOG 1 buttons=' + ('1' if scenario in ('no-storage', 'empty-storage') else '2'),
                              result.stdout)
                self.assertFalse((storage / 'transfer').exists())
                if scenario in ('no-storage', 'empty-storage'):
                    self.assertEqual((storage / 'yakumo-fatal.log').read_bytes(), b'older fatal log')
                elif scenario == 'missing-log':
                    self.assertFalse((storage / 'yakumo-fatal.log').exists())
                else:
                    self.assertEqual((storage / 'yakumo-fatal.log').read_bytes(), b'current fatal-process log\n')
                    self.assertEqual((storage / 'yakumo.log').read_bytes(), b'current fatal-process log\n')
                if scenario in ('save', 'retry'):
                    self.assertIn('The log was saved to picked fixture/MHP3-Relink log ', result.stdout)
                if scenario in ('cancel', 'retry'):
                    self.assertIn('The log was not saved: no folder was chosen.', result.stdout)
                if scenario == 'copy-error':
                    self.assertIn('The log was not saved: provider denied.', result.stdout)


if __name__ == '__main__':
    unittest.main()
