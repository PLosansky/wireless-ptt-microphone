"""FunkPTT configuration protocol, also used by the Windows Forms frontend."""
import json
import sys
import hid


def open_device():
    devices = [d for d in hid.enumerate(0xCAFE, 0x4019) if d['usage_page'] == 0xFF00]
    if len(devices) != 1:
        raise RuntimeError('Bitte genau einen FunkPTT-Empfänger anschließen.')
    device = hid.device()
    device.open_path(devices[0]['path'])
    return device


def validate(config):
    enabled, modifier, keys = config['enabled'], config['modifier'], config['keys']
    if type(enabled) is not bool or type(modifier) is not int or not 0 <= modifier <= 255:
        raise ValueError('Ungültige Konfiguration.')
    if not isinstance(keys, list) or len(keys) > 6:
        raise ValueError('Höchstens sechs normale Tasten sind möglich.')
    if any(type(k) is not int or not 4 <= k <= 0xA4 for k in keys) or len(set(keys)) != len(keys):
        raise ValueError('Ungültige oder doppelte Tasten.')
    if enabled != bool(modifier or keys):
        raise ValueError('Leere Kombination oder widersprüchliche Einstellung.')
    return bytes([1, int(enabled), modifier] + keys + [0] * (6-len(keys)) + [0]*23)


def read_config(device, button=1):
    report = 5 if button == 2 else 4
    raw = bytes(device.get_feature_report(report, 33))
    if len(raw) != 33 or raw[0] != report or raw[1] != 1:
        raise RuntimeError('Konfiguration nicht unterstützt. S3-Firmware aktualisieren.')
    p = raw[1:]
    config = dict(enabled=bool(p[1]), modifier=p[2], keys=[k for k in p[3:9] if k])
    validate(config)
    config['result'] = p[9]
    config['label'] = describe(config)
    if button == 2: config['sender_buttons'] = p[10]
    return config


def describe(config):
    if not config['enabled']:
        return 'Keine Taste senden'
    modifiers = ['Strg', 'Umschalt', 'Alt', 'Windows', 'Strg rechts', 'Umschalt rechts', 'Alt rechts', 'Windows rechts']
    names = {40:'Enter',41:'Escape',42:'Rücktaste',43:'Tab',44:'Leertaste',
             73:'Einfügen',74:'Pos1',75:'Bild auf',76:'Entfernen',77:'Ende',78:'Bild ab',
             79:'Rechts',80:'Links',81:'Ab',82:'Auf'}
    names.update({4+i: chr(65+i) for i in range(26)})
    names.update({58+i: f'F{i+1}' for i in range(12)})
    names.update({104+i: f'F{i+13}' for i in range(12)})
    names.update({30+i: str((i+1)%10) for i in range(10)})
    if sys.platform == 'win32':
        import ctypes
        scans=[0x1e,0x30,0x2e,0x20,0x12,0x21,0x22,0x23,0x17,0x24,0x25,0x26,0x32,
               0x31,0x18,0x19,0x10,0x13,0x1f,0x14,0x16,0x2f,0x11,0x2d,0x15,0x2c]
        physical=dict(enumerate(scans,4))
        physical.update({45:0x0c,46:0x0d,47:0x1a,48:0x1b,49:0x2b,51:0x27,
                         52:0x28,53:0x29,54:0x33,55:0x34,56:0x35,100:0x56})
        for usage,scan in physical.items():
            label=ctypes.create_unicode_buffer(64)
            if ctypes.windll.user32.GetKeyNameTextW(scan<<16,label,64): names[usage]=label.value
    # USB usages describe physical keys. Windows maps them using its active layout.
    return ' + '.join([name for i,name in enumerate(modifiers) if config['modifier'] & (1<<i)] +
                      [names.get(k, f'HID 0x{k:02X}') for k in config['keys']])


def from_virtual_keys(vks):
    import ctypes
    # Set-1 scan codes map physical positions; this preserves German Y/Z and OEM keys.
    scan = {0x1e:4,0x30:5,0x2e:6,0x20:7,0x12:8,0x21:9,0x22:10,0x23:11,0x17:12,
            0x24:13,0x25:14,0x26:15,0x32:16,0x31:17,0x18:18,0x19:19,0x10:20,
            0x13:21,0x1f:22,0x14:23,0x16:24,0x2f:25,0x11:26,0x2d:27,0x15:28,0x2c:29,
            0x0c:45,0x0d:46,0x1a:47,0x1b:48,0x2b:49,0x27:51,0x28:52,0x29:53,
            0x33:54,0x34:55,0x35:56,0x56:100}
    direct = {13:40,27:41,8:42,9:43,32:44,20:57,44:70,145:71,19:72,
              45:73,36:74,33:75,46:76,35:77,34:78,39:79,37:80,40:81,38:82,
              144:83,111:84,106:85,109:86,107:87,110:99,93:101}
    direct.update({48+i:39 if i==0 else 29+i for i in range(10)})
    direct.update({112+i:58+i if i<12 else 104+i-12 for i in range(24)})
    direct.update({96+i:98 if i==0 else 88+i for i in range(10)})
    mods={16:2,17:1,18:4,91:8,92:128,160:2,161:32,162:1,163:16,164:4,165:64}
    modifier=0;keys=[]
    for vk in vks:
        if vk in mods:
            modifier |= mods[vk]
            continue
        usage=direct.get(vk)
        if usage is None:
            usage=scan.get(ctypes.windll.user32.MapVirtualKeyW(vk,0)&255)
        if usage is None:
            raise ValueError(f'Taste {vk} wird nicht unterstützt (keine normale USB-Tastaturtaste).')
        if usage not in keys: keys.append(usage)
    config=dict(enabled=True, modifier=modifier, keys=keys)
    validate(config)
    config['label']=describe(config)
    return config


def run(command, data=None):
    if command=='capture': return from_virtual_keys(data)
    device=open_device()
    try:
        if command=='save':
            button=data.get('button', 1)
            if type(button) is not int or button not in (1, 2): raise ValueError('Ungültige PTT-Taste.')
            packet=validate(data)
            device.send_feature_report(bytes([5 if button == 2 else 4])+packet)
            actual=read_config(device, button)
            errors={1:'Ungültige Konfiguration.',2:'PTT ist aktiv. Bitte zuerst loslassen.',3:'Speichern im Flash fehlgeschlagen.'}
            if actual['result']: raise RuntimeError(errors.get(actual['result'],'Unbekannter Gerätefehler.'))
            if validate(actual)!=packet: raise RuntimeError('Rücklesen stimmt nicht mit der Auswahl überein.')
            return actual
        if command=='status':
            config=read_config(device)
            raw=bytes(device.get_feature_report(2,33))
            if len(raw)!=33 or raw[0]!=2: raise RuntimeError('Ungültiger Gerätestatus.')
            try: second=read_config(device, 2)
            except (OSError, RuntimeError): second=None
            return dict(config=config, config2=second, dual_config=second is not None,
                        paired=bool(raw[2]), pairing=bool(raw[3]),ptt=bool(raw[4]))
        raise ValueError('Unbekannter Befehl.')
    finally: device.close()


if __name__=='__main__':
    try:
        command=sys.argv[1]
        data=json.load(sys.stdin) if command in ('save','capture') else None
        print(json.dumps(dict(ok=True,data=run(command,data))))
    except Exception as exc:
        print(json.dumps(dict(ok=False,error=str(exc))))
        sys.exit(1)
