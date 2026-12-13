"""Fetch the pinned TinyUSB dependency without modifying unrelated checkouts."""
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / 'components' / 'tinyusb'
COMMIT = '86ad6e56c1700e85f1c5678607a762cfe3aa2f47'


def git(*args):
    return subprocess.check_output(['git', *args], text=True).strip()


def main():
    if not DEST.exists():
        DEST.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(['git', 'clone', '--branch', '0.18.0', '--depth', '1',
                        'https://github.com/hathach/tinyusb.git', str(DEST)], check=True)
    if git('-C', str(DEST), 'rev-parse', 'HEAD') != COMMIT:
        raise SystemExit('Existing TinyUSB checkout is not the expected commit; no files changed.')
    overlay = ROOT / 'cmake' / 'tinyusb-component.cmake'
    target = DEST / 'CMakeLists.txt'
    if target.exists() and target.read_bytes() != overlay.read_bytes():
        raise SystemExit('Existing component file differs; refusing to overwrite it.')
    shutil.copyfile(overlay, target)
    print('TinyUSB ready:', COMMIT)


if __name__ == '__main__':
    main()
