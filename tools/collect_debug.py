"""Read-only live diagnostics. No audio capture, resets, stay-awake or test commands."""
import argparse
import json
import time
from datetime import datetime
from pathlib import Path

import hid
import serial
from serial.tools import list_ports


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', help='Sender port, e.g. COM8; required if multiple ESP devices are attached')
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    folder = root / 'debug-logs' / datetime.now().strftime('%Y-%m-%d_%H-%M-%S-%f')
    folder.mkdir(parents=True)
    print('FunkPTT Live-Diagnose\nLogs: ' + str(folder), flush=True)
    print('Beide Boards per USB anschließen. PTT normal benutzen.\n'
          'Der Sender-Port darf nicht gleichzeitig in einem anderen Programm geöffnet sein.\n'
          'Beenden mit Strg+C. Es wird keine Sprache aufgenommen.\n', flush=True)
    receiver = sender = None
    pending = b''
    last_status = None
    next_discovery = next_status = 0
    last_problem = None
    with (folder / 'live.log').open('a', encoding='utf-8', buffering=1) as log, \
         (folder / 'receiver.jsonl').open('a', encoding='utf-8', buffering=1) as states:
        def emit(source, message):
            line = f'{datetime.now().astimezone().isoformat(timespec="milliseconds")} [{source}] {message}'
            print(line, flush=True)
            log.write(line + '\n')

        emit('INFO', 'Start; Einstellungen unverändert; keine Audioaufnahme.')
        try:
            while True:
                now = time.monotonic()
                if now >= next_discovery:
                    next_discovery = now + 1
                    if receiver is None:
                        devices = [d for d in hid.enumerate(0xCAFE, 0x4019)
                                   if d.get('usage_page') == 0xFF00]
                        if len(devices) == 1:
                            candidate = hid.device()
                            try:
                                candidate.open_path(devices[0]['path'])
                                receiver = candidate
                                emit('USB', 'S3 verbunden')
                            except OSError:
                                candidate.close()
                    if sender is None:
                        ports = [p for p in list_ports.comports()
                                 if (p.device == args.port if args.port else (p.vid == 0x303A and p.pid == 0x1001))]
                        if len(ports) == 1:
                            candidate = serial.Serial(port=None, baudrate=115200, timeout=0)
                            candidate.dtr = False
                            candidate.rts = False
                            candidate.port = ports[0].device
                            try:
                                candidate.open()
                                sender = candidate
                                last_problem = None
                                emit('USB', 'Sender verbunden: ' + ports[0].device)
                            except (OSError, serial.SerialException) as exc:
                                candidate.close()
                                problem = str(exc)
                                if problem != last_problem:
                                    emit('USB', 'Sender nicht lesbar: ' + problem)
                                    last_problem = problem
                if sender is not None:
                    try:
                        pending += sender.read(min(sender.in_waiting, 8192))
                        while b'\n' in pending:
                            line, pending = pending.split(b'\n', 1)
                            emit('TX', line.decode('utf-8', errors='replace').rstrip('\r'))
                        if len(pending) > 16384:
                            emit('TX', pending.decode('utf-8', errors='replace'))
                            pending = b''
                    except (OSError, serial.SerialException):
                        if pending:
                            emit('TX', pending.decode('utf-8', errors='replace'))
                            pending = b''
                        sender.close()
                        sender = None
                        emit('USB', 'Sender getrennt (bei Deep Sleep normal)')
                if receiver is not None and now >= next_status:
                    next_status = now + .2
                    try:
                        raw = bytes(receiver.get_feature_report(2, 33))
                        if len(raw) != 33 or raw[0] != 2:
                            raise OSError('Ungültiger Statusbericht')
                        p = raw[1:]
                        status = dict(paired=bool(p[1]), pairing=bool(p[2]), ptt=bool(p[3]),
                                      packets=int.from_bytes(p[12:16], 'little'),
                                      lost_samples=int.from_bytes(p[16:20], 'little'),
                                      underruns=int.from_bytes(p[20:24], 'little'),
                                      audio_frames=int.from_bytes(p[24:28], 'little'),
                                      queue_drops=int.from_bytes(p[28:32], 'little'))
                        states.write(json.dumps(dict(time=datetime.now().astimezone().isoformat(), **status)) + '\n')
                        important = (status['paired'], status['pairing'], status['ptt'],
                                     status['lost_samples'], status['underruns'], status['queue_drops'])
                        if important != last_status:
                            emit('S3', json.dumps(status))
                            last_status = important
                    except OSError as exc:
                        emit('USB', 'S3 nicht lesbar: ' + str(exc))
                        receiver.close()
                        receiver = None
                time.sleep(.03)
        except KeyboardInterrupt:
            emit('INFO', 'Aufzeichnung beendet.')
        finally:
            if pending:
                emit('TX', pending.decode('utf-8', errors='replace'))
            if sender is not None:
                sender.close()
            if receiver is not None:
                receiver.close()
    print('\nGespeichert in: ' + str(folder))


if __name__ == '__main__':
    main()
