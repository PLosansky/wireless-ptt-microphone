"""Read receiver radio diagnostics (feature report 6); never changes settings."""
import argparse
import json
import time

import hid

FIELDS = ['tx_attempts', 'tx_api_errors', 'last_tx_error', 'tx_success',
          'tx_failure', 'audio_received', 'audio_accepted', 'last_audio_header']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serial', help='USB serial number if multiple receivers are attached')
    parser.add_argument('--watch-seconds', type=float, default=0)
    args = parser.parse_args()
    devices = [d for d in hid.enumerate(0xCAFE, 0x4019) if d.get('usage_page') == 0xFF00
               and (not args.serial or d.get('serial_number') == args.serial)]
    if len(devices) != 1:
        raise RuntimeError('Select exactly one receiver, optionally with --serial.')
    device = hid.device()
    try:
        device.open_path(devices[0]['path'])
        until = time.monotonic() + args.watch_seconds
        while True:
            raw = bytes(device.get_feature_report(6, 33))
            if len(raw) != 33 or raw[0] != 6:
                raise RuntimeError('Receiver firmware with radio feature report 6 required.')
            values = [int.from_bytes(raw[i:i + 4], 'little') for i in range(1, 33, 4)]
            result = dict(zip(FIELDS, values))
            header = result['last_audio_header']
            result.update(audio_version=header & 255, audio_flags=(header >> 8) & 255,
                          audio_samples=header >> 16)
            print(json.dumps(result), flush=True)
            if time.monotonic() >= until:
                break
            time.sleep(.5)
    finally:
        device.close()


if __name__ == '__main__':
    main()
