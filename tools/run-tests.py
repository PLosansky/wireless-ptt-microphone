"""Run actual C PTT/receiver state tests with host SDK shims, plus Python tests."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
HEADERS = ['freertos/FreeRTOS.h', 'freertos/queue.h', 'esp_wifi.h', 'esp_event.h',
           'esp_now.h', 'esp_mac.h', 'esp_random.h', 'esp_timer.h', 'esp_system.h',
           'soc/rtc_cntl_reg.h', 'soc/soc.h', 'nvs_flash.h', 'nvs.h', 'mbedtls/md.h']


def main():
    compiler = os.environ.get('CC') or shutil.which('cc') or shutil.which('cl')
    if not compiler:
        raise SystemExit('A host C compiler is required (cc or a Visual Studio Developer shell).')
    with tempfile.TemporaryDirectory(prefix='funkptt-tests-') as name:
        folder = Path(name)
        for header in HEADERS:
            path = folder / header
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('#include "sdk_stub.h"\n')
        shutil.copyfile(ROOT / 'tests' / 'sdk_stub.h', folder / 'sdk_stub.h')
        for source in ['test_buttons.c', 'test_receiver.c']:
            exe = folder / (Path(source).stem + ('.exe' if os.name == 'nt' else ''))
            if Path(compiler).stem.lower() == 'cl':
                command = [compiler, '/nologo', '/std:c11', '/I' + str(folder),
                           str(ROOT / 'tests' / source), '/Fe:' + str(exe)]
            else:
                command = [compiler, '-std=c11', '-I', str(folder),
                           str(ROOT / 'tests' / source), '-o', str(exe)]
            subprocess.run(command, cwd=folder, check=True)
            subprocess.run([str(exe)], check=True)
    subprocess.run([sys.executable, '-m', 'unittest', 'discover', '-s', str(ROOT / 'tests'),
                    '-p', 'test_*.py', '-v'], check=True)


if __name__ == '__main__':
    main()
