"""Exercise the P2G installer and boot in a disposable memory stick."""
from hashlib import sha256
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

exe, iso = (Path(path).resolve(strict=True) for path in sys.argv[1:])
out = Path(__file__).resolve().parents[1] / 'out'
out.mkdir(exist_ok=True)
with TemporaryDirectory(dir=out, prefix='p2g-') as tmp:
    data = Path(tmp) / 'data'
    cmd = [exe, '--data-dir', data]
    env = dict(os.environ, MHP3RD_NO_RENDER='1', MHP3RD_NO_AUDIO='1',
               MHP3RD_UNTHROTTLED='1', PSPRECOMP_MAX_DISPATCHES='100000')
    env.pop('MHP2G_GAME_DIR', None)
    subprocess.run([*cmd, '--install', iso, '--in-place'], check=True, env=env, timeout=30)
    elf = data / 'EBOOT.ELF'
    ini = data / 'settings.ini'
    expected = ini.read_bytes()
    assert not (data / 'disc.iso').exists()
    assert str(iso).encode() in expected
    assert sha256(elf.read_bytes()).hexdigest() == '3c647a6f43db740379498bdc320f9a28a6c4bf9a45c2737b27c980f0187e6b82'

    broken = Path(tmp) / 'truncated.iso'
    with iso.open('rb') as image:
        broken.write_bytes(image.read(2**20))
    bad = subprocess.run([*cmd, '--install', broken, '--in-place'], capture_output=True, env=env, timeout=10)
    assert bad.returncode == 1 and b'Setup failed' in bad.stderr and ini.read_bytes() == expected

    # A JAL to an import in the same AOT unit must reach HLE to start user_main.
    run = subprocess.run(cmd, capture_output=True, env=env, timeout=30)
    assert run.returncode == 4 and b'Dispatch limit reached' in run.stdout, (run.stdout[-1200:], run.stderr[-500:])
    assert b'0x089094D4' in run.stdout and b'user_main' in run.stdout and b'fakeRofsLoader' in run.stdout
    print('P2G install, rejected truncated image and boot passed.')
