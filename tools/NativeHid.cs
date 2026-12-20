using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Win32.SafeHandles;

public sealed class NativeHid : IDisposable {
    public static Action<string> Trace;
    SafeFileHandle handle;
    [StructLayout(LayoutKind.Sequential)] struct InterfaceData {
        public int size; public Guid guid; public int flags; public IntPtr reserved;
    }
    [DllImport("hid.dll")] static extern void HidD_GetHidGuid(out Guid guid);
    [DllImport("hid.dll",SetLastError=true)] static extern bool HidD_GetFeature(SafeFileHandle h,byte[] data,int length);
    [DllImport("hid.dll",SetLastError=true)] static extern bool HidD_SetFeature(SafeFileHandle h,byte[] data,int length);
    [DllImport("hid.dll")] static extern bool HidD_GetPreparsedData(SafeFileHandle h,out IntPtr data);
    [DllImport("hid.dll")] static extern bool HidD_FreePreparsedData(IntPtr data);
    [DllImport("hid.dll")] static extern int HidP_GetCaps(IntPtr data,IntPtr caps);
    [DllImport("setupapi.dll",CharSet=CharSet.Unicode,SetLastError=true)] static extern IntPtr SetupDiGetClassDevs(ref Guid guid,IntPtr enumerator,IntPtr parent,uint flags);
    [DllImport("setupapi.dll",SetLastError=true)] static extern bool SetupDiEnumDeviceInterfaces(IntPtr list,IntPtr device,ref Guid guid,uint index,ref InterfaceData data);
    [DllImport("setupapi.dll",CharSet=CharSet.Unicode,SetLastError=true)] static extern bool SetupDiGetDeviceInterfaceDetail(IntPtr list,ref InterfaceData data,IntPtr detail,uint length,out uint required,IntPtr device);
    [DllImport("setupapi.dll")] static extern bool SetupDiDestroyDeviceInfoList(IntPtr list);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)] static extern SafeFileHandle CreateFile(string path,uint access,uint share,IntPtr security,uint creation,uint flags,IntPtr template);
    [DllImport("user32.dll")] static extern uint MapVirtualKey(uint code,uint type);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetKeyNameText(int scan,StringBuilder name,int length);

    public NativeHid() {
        Guid guid;HidD_GetHidGuid(out guid);
        IntPtr list=SetupDiGetClassDevs(ref guid,IntPtr.Zero,IntPtr.Zero,18);
        if(list==new IntPtr(-1))throw new Win32Exception();
        var found=new List<SafeFileHandle>();
        try {
            for(uint i=0;;i++) {
                var item=new InterfaceData {size=Marshal.SizeOf(typeof(InterfaceData))};
                if(!SetupDiEnumDeviceInterfaces(list,IntPtr.Zero,ref guid,i,ref item)) {
                    if(Marshal.GetLastWin32Error()!=259)throw new Win32Exception();
                    break;
                }
                uint size;SetupDiGetDeviceInterfaceDetail(list,ref item,IntPtr.Zero,0,out size,IntPtr.Zero);
                IntPtr detail=Marshal.AllocHGlobal((int)size);
                try {
                    Marshal.WriteInt32(detail,IntPtr.Size==8?8:6);
                    if(!SetupDiGetDeviceInterfaceDetail(list,ref item,detail,size,out size,IntPtr.Zero))throw new Win32Exception();
                    string path=Marshal.PtrToStringUni(IntPtr.Add(detail,4));
                    if(path.IndexOf("vid_cafe&pid_4019",StringComparison.OrdinalIgnoreCase)<0)continue;
                    var candidate=CreateFile(path,0,3,IntPtr.Zero,3,0,IntPtr.Zero);
                    bool keep=false;
                    try {
                        IntPtr parsed;
                        if(candidate.IsInvalid || !HidD_GetPreparsedData(candidate,out parsed)){if(Trace!=null)Trace("Open/caps failed: "+Marshal.GetLastWin32Error());continue;}
                        try {
                            IntPtr caps=Marshal.AllocHGlobal(64);
                            try {
                                int result=HidP_GetCaps(parsed,caps);
                                if(Trace!=null)Trace("Caps="+result.ToString("X")+" page="+((ushort)Marshal.ReadInt16(caps,2)).ToString("X")+" feature="+Marshal.ReadInt16(caps,8));
                                if(result==0x110000 && (ushort)Marshal.ReadInt16(caps,2)==0xFF00 && Marshal.ReadInt16(caps,8)>=33) {
                                    found.Add(candidate);keep=true;
                                }
                            } finally {Marshal.FreeHGlobal(caps);}
                        } finally {HidD_FreePreparsedData(parsed);}
                    } finally {if(!keep)candidate.Dispose();}
                } finally {Marshal.FreeHGlobal(detail);}
            }
            if(found.Count!=1)throw new Exception("Bitte genau einen FunkPTT-Empfänger anschließen.");
            handle=found[0];found.Clear();
        } finally {foreach(var h in found)h.Dispose();SetupDiDestroyDeviceInfoList(list);}
    }
    public void Dispose(){if(handle!=null)handle.Dispose();}
    byte[] Read(byte id) {
        var data=new byte[33];data[0]=id;
        if(!HidD_GetFeature(handle,data,data.Length))throw new Exception("USB-Lesen fehlgeschlagen. Empfänger neu verbinden und Firmware prüfen.",new Win32Exception());
        if(data[0]!=id)throw new Exception("Ungültiger USB-Bericht.");
        return data;
    }
    public Shortcut ReadConfig(int button=1) {
        var data=Read((byte)(button==2?5:4));
        if(data[1]!=1)throw new Exception("Diese Firmware unterstützt die Konfiguration nicht.");
        var c=new Shortcut {enabled=data[2]!=0,modifier=data[3],keys=data.Skip(4).Take(6).Where(x=>x!=0).Select(x=>(int)x).ToArray(),result=data[10]};
        if(data[2]>1)throw new Exception("Ungültiger Gerätestatus.");
        Packet(c);c.label=Describe(c);return c;
    }
    public DeviceStatus Status() {
        var c=ReadConfig();var p=Read(2);
        Shortcut second=null;int buttons=0;
        try {var extended=Read(5);second=DecodeExtended(extended);buttons=extended[11];}
        catch(Exception) { /* Legacy firmware has no feature report 5. */ }
        return new DeviceStatus {config=c,config2=second,dualConfig=second!=null,senderButtons=buttons,paired=p[2]!=0,pairing=p[3]!=0,ptt=p[4]!=0};
    }
    public Shortcut Save(Shortcut c,int button=1) {
        var data=Packet(c,button);
        if(!HidD_SetFeature(handle,data,data.Length))throw new Exception("USB-Schreiben fehlgeschlagen.",new Win32Exception());
        var actual=ReadConfig(button);
        string[] errors={"","Ungültige Konfiguration.","PTT ist aktiv. Bitte zuerst loslassen.","Speichern im Flash fehlgeschlagen."};
        if(actual.result!=0)throw new Exception(actual.result<errors.Length?errors[actual.result]:"Unbekannter Gerätefehler.");
        if(!Packet(actual,button).SequenceEqual(data))throw new Exception("Rücklesen stimmt nicht mit der Auswahl überein.");
        return actual;
    }
    static Shortcut DecodeExtended(byte[] data) {
        if(data.Length!=33 || data[0]!=5 || data[1]!=1 || data[2]>1 || data[11]>2)throw new Exception("Ungültiger PTT-2-Bericht.");
        var c=new Shortcut {enabled=data[2]!=0,modifier=data[3],keys=data.Skip(4).Take(6).Where(x=>x!=0).Select(x=>(int)x).ToArray(),result=data[10]};
        Packet(c,2);c.label=Describe(c);return c;
    }
    public static byte[] Packet(Shortcut c,int button=1) {
        if(button!=1 && button!=2)throw new Exception("Ungültige PTT-Taste.");
        if(c==null || c.keys==null || c.modifier<0 || c.modifier>255 || c.keys.Length>6 ||
           c.keys.Any(k=>k<4 || k>164) || c.keys.Distinct().Count()!=c.keys.Length ||
           c.enabled!=(c.modifier!=0 || c.keys.Length!=0))throw new Exception("Ungültige Kombination: maximal sechs normale Tasten plus Modifikatoren.");
        var data=new byte[33];data[0]=(byte)(button==2?5:4);data[1]=1;data[2]=(byte)(c.enabled?1:0);data[3]=(byte)c.modifier;
        for(int i=0;i<c.keys.Length;i++)data[4+i]=(byte)c.keys[i];return data;
    }
    static readonly int[] LetterScans={0x1e,0x30,0x2e,0x20,0x12,0x21,0x22,0x23,0x17,0x24,0x25,0x26,0x32,0x31,0x18,0x19,0x10,0x13,0x1f,0x14,0x16,0x2f,0x11,0x2d,0x15,0x2c};
    static readonly Dictionary<int,int> OtherScans=new Dictionary<int,int>{{45,12},{46,13},{47,26},{48,27},{49,43},{51,39},{52,40},{53,41},{54,51},{55,52},{56,53},{100,86}};
    public static Shortcut Capture(int[] vks) {
        var mods=new Dictionary<int,int>{{16,2},{17,1},{18,4},{91,8},{92,128},{160,2},{161,32},{162,1},{163,16},{164,4},{165,64}};
        var direct=new Dictionary<int,int>{{13,40},{27,41},{8,42},{9,43},{32,44},{20,57},{44,70},{145,71},{19,72},{45,73},{36,74},{33,75},{46,76},{35,77},{34,78},{39,79},{37,80},{40,81},{38,82},{144,83},{111,84},{106,85},{109,86},{107,87},{110,99},{93,101}};
        int modifier=0;var keys=new List<int>();
        foreach(int vk in vks) {
            int value;
            if(mods.TryGetValue(vk,out value)){modifier|=value;continue;}
            if(vk>=48 && vk<=57)value=vk==48?39:vk-48+29;
            else if(vk>=112 && vk<=135)value=vk<124?vk-112+58:vk-124+104;
            else if(vk>=96 && vk<=105)value=vk==96?98:vk-96+88;
            else if(!direct.TryGetValue(vk,out value)) {
                int scan=(int)(MapVirtualKey((uint)vk,0)&255);
                int letter=Array.IndexOf(LetterScans,scan);
                value=letter>=0?letter+4:OtherScans.Where(p=>p.Value==scan).Select(p=>p.Key).FirstOrDefault();
                if(value==0)throw new Exception("Diese Taste ist keine unterstützte USB-Tastaturtaste.");
            }
            if(!keys.Contains(value))keys.Add(value);
        }
        var c=new Shortcut {enabled=true,modifier=modifier,keys=keys.ToArray()};Packet(c);c.label=Describe(c);return c;
    }
    public static string Describe(Shortcut c) {
        if(!c.enabled)return "Keine Taste senden";
        string[] mods={"Strg","Umschalt","Alt","Windows","Strg rechts","Umschalt rechts","Alt rechts","Windows rechts"};
        var names=new Dictionary<int,string>{{40,"Enter"},{41,"Escape"},{42,"Rücktaste"},{43,"Tab"},{44,"Leertaste"},{73,"Einfügen"},{74,"Pos1"},{75,"Bild auf"},{76,"Entfernen"},{77,"Ende"},{78,"Bild ab"},{79,"Rechts"},{80,"Links"},{81,"Ab"},{82,"Auf"}};
        var parts=new List<string>();for(int i=0;i<8;i++)if((c.modifier&(1<<i))!=0)parts.Add(mods[i]);
        foreach(int k in c.keys) {
            string name;int scan=0;
            if(k>=4 && k<=29)scan=LetterScans[k-4];else OtherScans.TryGetValue(k,out scan);
            var label=new StringBuilder(64);
            if(scan!=0 && GetKeyNameText(scan<<16,label,64)>0)name=label.ToString();
            else if(k>=58 && k<=69)name="F"+(k-57);
            else if(k>=104 && k<=115)name="F"+(k-91);
            else if(k>=30 && k<=39)name=((k-29)%10).ToString();
            else if(!names.TryGetValue(k,out name))name="HID 0x"+k.ToString("X2");
            parts.Add(name);
        }
        return String.Join(" + ",parts);
    }
}
