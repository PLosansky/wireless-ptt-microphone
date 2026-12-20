import importlib.util
from pathlib import Path
import sys
import types
import unittest

# The wire codec can be tested without physical HID hardware or hidapi.
sys.modules.setdefault('hid', types.ModuleType('hid'))
spec = importlib.util.spec_from_file_location('configure', Path(__file__).parents[1] / 'tools/configure_device.py')
config = importlib.util.module_from_spec(spec)
spec.loader.exec_module(config)


class Device:
    def __init__(self, dual=True):
        self.dual = dual
        self.values = {4: dict(enabled=True, modifier=1, keys=[20]),
                       5: dict(enabled=True, modifier=0, keys=[105])}
        self.writes = []

    def get_feature_report(self, report, length):
        if report == 5 and not self.dual:
            raise OSError('unsupported report')
        if report == 2:
            return bytes([2, 1, 1, 0, 0] + [0] * 28)
        return bytes([report]) + config.validate(self.values[report])

    def send_feature_report(self, raw):
        self.writes.append(raw)
        self.values[raw[0]] = dict(enabled=bool(raw[2]), modifier=raw[3], keys=[k for k in raw[4:10] if k])

    def close(self):
        pass


class ConfigurationTests(unittest.TestCase):
    def test_legacy_config_is_unchanged(self):
        d = Device(False)
        config.open_device = lambda: d
        status = config.run('status')
        self.assertFalse(status['dual_config'])
        self.assertEqual(status['config']['keys'], [20])
        self.assertEqual(d.writes, [])

    def test_independent_shortcuts(self):
        d = Device()
        config.open_device = lambda: d
        before = config.validate(d.values[4])
        result = config.run('save', dict(button=2, enabled=True, modifier=2, keys=[104]))
        self.assertEqual(result['keys'], [104])
        self.assertEqual(d.writes[0][0], 5)
        self.assertEqual(config.validate(d.values[4]), before)
        self.assertTrue(config.run('status')['dual_config'])

    def test_disabled_audio_only(self):
        raw = config.validate(dict(enabled=False, modifier=0, keys=[]))
        self.assertEqual(len(raw), 32)
        self.assertEqual(raw[:3], bytes([1, 0, 0]))

    def test_invalid_combinations(self):
        for value in [dict(enabled=True, modifier=0, keys=[]),
                      dict(enabled=False, modifier=1, keys=[]),
                      dict(enabled=True, modifier=0, keys=[104, 104]),
                      dict(enabled=True, modifier=256, keys=[105]),
                      dict(enabled=True, modifier=0, keys=[1])]:
            with self.assertRaises(ValueError):
                config.validate(value)

    def test_invalid_button_cannot_write(self):
        d = Device()
        config.open_device = lambda: d
        with self.assertRaises(ValueError):
            config.run('save', dict(button=3, enabled=True, modifier=0, keys=[104]))
        self.assertFalse(d.writes)
