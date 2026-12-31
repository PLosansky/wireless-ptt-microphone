"""Build isolated IDF 5.4.1 targets and package flash components (no device NVS)."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
TARGETS = {
    'sender-esp32c3': ('sender', 'esp32c3', 'funk_ptt_sender'),
    'sender-esp32s3': ('sender', 'esp32s3', 'funk_ptt_sender'),
    'receiver-esp32s3': ('.', 'esp32s3', 'funk_ptt_receiver'),
    'receiver-esp32s3-devkit': ('.', 'esp32s3', 'funk_ptt_receiver'),
}


def build(name, led_gpio=None):
    project, chip, app = TARGETS[name]
    source = ROOT / project
    folder = Path(os.environ.get('FP_BUILD_ROOT', ROOT / 'build')) / name
    idf = Path(os.environ['IDF_PATH']) / 'tools' / 'idf.py'
    led = led_gpio if led_gpio is not None else (48 if name == 'receiver-esp32s3-devkit' else 21)
    board = ['-DFP_RECEIVER_LED_GPIO=' + str(led)] if project == '.' else []
    subprocess.run([sys.executable, str(idf), '-C', str(source), '-B', str(folder),
                    '-DIDF_TARGET=' + chip, '-DSDKCONFIG=' + str(folder / 'sdkconfig'),
                    *board, 'build'], check=True)
    output = ROOT / 'dist' / name
    output.mkdir(parents=True, exist_ok=True)
    args = json.loads((folder / 'flasher_args.json').read_text())
    files = {}
    for offset, filename in args['flash_files'].items():
        dest = Path(filename).name
        shutil.copyfile(folder / filename, output / dest)
        files[offset] = dest
    args['flash_files'] = files
    # Also normalize the named paths for esptool --flash arguments consumers.
    for value in args.values():
        if isinstance(value, dict) and 'file' in value:
            value['file'] = Path(value['file']).name
    (output / 'flasher_args.json').write_text(json.dumps(args, indent=2) + '\n')
    flash = ['--chip', chip, '--baud', '460800', '--before', 'default_reset',
             '--after', 'hard_reset', 'write_flash', '--flash_mode', 'dio',
             '--flash_freq', '80m', '--flash_size', '4MB']
    for offset, filename in files.items():
        flash += [offset, filename]
    (output / 'flash_args').write_text(' '.join(flash) + '\n')
    # A merged factory image spans erased gaps, including NVS. Never use to update.
    merge = [sys.executable, '-m', 'esptool', '--chip', chip, 'merge_bin',
             '-o', 'factory.bin', '--flash_mode', 'dio', '--flash_freq', '80m',
             '--flash_size', '4MB']
    for offset, filename in files.items():
        merge += [offset, filename]
    subprocess.run(merge, cwd=output, check=True)
    (output / 'README.txt').write_text(
        (('Receiver RGB GPIO: ' + str(led) + '\n') if project == '.' else '') +
        'Update preserving pairing/settings: run from this directory:\n'
        'python -m esptool --port COMx @flash_args\n'
        'Do not erase_flash. factory.bin is ONLY for blank boards: flashing it\n'
        'at offset 0 erases the NVS gaps and loses pairing/settings.\n')
    manifest = {p.name: hashlib.sha256(p.read_bytes()).hexdigest()
                for p in output.iterdir() if p.is_file() and p.name != 'SHA256.json'}
    (output / 'SHA256.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print('Packaged:', output)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('target', choices=[*TARGETS, 'all'], default='all', nargs='?')
    parser.add_argument('--receiver-led-gpio', type=int, choices=range(49), metavar='GPIO')
    args = parser.parse_args()
    if args.receiver_led_gpio is not None and not args.target.startswith('receiver-'):
        parser.error('--receiver-led-gpio requires one receiver target')
    for target in TARGETS if args.target == 'all' else [args.target]:
        build(target, args.receiver_led_gpio)
