using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Text;
using System.Web.Script.Serialization;
using System.Windows.Forms;

public class Shortcut {
    public bool enabled { get; set; }
    public int modifier { get; set; }
    public int[] keys { get; set; }
    public string label { get; set; }
    public string name { get; set; }
    public int result { get; set; }
}
public class DeviceStatus {
    public Shortcut config { get; set; }
    public Shortcut config2 { get; set; }
    public bool dualConfig { get; set; }
    public int senderButtons { get; set; }
    public bool paired { get; set; }
    public bool pairing { get; set; }
    public bool ptt { get; set; }
}
public class Reply<T> {
    public bool ok { get; set; }
    public string error { get; set; }
    public T data { get; set; }
}
public class Configurator : Form, IMessageFilter {
    readonly string root=AppDomain.CurrentDomain.BaseDirectory;
    readonly JavaScriptSerializer json=new JavaScriptSerializer();
    readonly List<Shortcut> presets=new List<Shortcut>();
    readonly HashSet<int> pressed=new HashSet<int>(), chord=new HashSet<int>();
    Label status,current,chosen;
    Button capture;
    ComboBox preset,pttButton;
    Shortcut selection;
    bool capturing;
    string PresetPath { get {return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"FunkPTT","user-presets.json");} }
    public Configurator() {
        Text="FunkPTT konfigurieren";ClientSize=new Size(640,450);
        StartPosition=FormStartPosition.CenterScreen;FormBorderStyle=FormBorderStyle.FixedDialog;
        MaximizeBox=false;Font=new Font("Segoe UI",10);AutoScaleMode=AutoScaleMode.Dpi;
        AddLabel("FunkPTT · Tastenkombination",22,18,590,30).Font=new Font(Font,FontStyle.Bold);
        status=AddLabel("Empfänger wird gesucht …",22,55,590,46);
        current=AddLabel("Auf dem Gerät: —",22,105,590,28);
        AddButton("Status auslesen",22,140,180,ReadStatus);
        pttButton=new ComboBox {DropDownStyle=ComboBoxStyle.DropDownList};pttButton.SetBounds(220,142,190,30);Controls.Add(pttButton);
        pttButton.Items.AddRange(new object[]{"PTT 1","PTT 2"});pttButton.SelectedIndex=0;
        pttButton.SelectedIndexChanged+=(s,e)=>Safe(()=>{if(capturing)EndCapture();ReadStatus();});
        preset=new ComboBox {DropDownStyle=ComboBoxStyle.DropDownList};preset.SetBounds(22,193,280,30);Controls.Add(preset);
        AddPreset("F9",0,66);AddPreset("F13",0,104);AddPreset("F14",0,105);AddPreset("Leertaste",0,44);AddPreset("Strg + Q",1,20);
        string warning=null;
        try {
            Directory.CreateDirectory(Path.GetDirectoryName(PresetPath));
            string legacy=Path.Combine(root,"user-presets.json");
            if(!File.Exists(PresetPath) && File.Exists(legacy))File.Copy(legacy,PresetPath);
        } catch {warning="Presetordner ist nicht beschreibbar.";}
        try {
            if(File.Exists(PresetPath)) {
                var saved=json.Deserialize<List<Shortcut>>(File.ReadAllText(PresetPath,Encoding.UTF8));
                foreach(var item in saved) {
                    if(item==null || String.IsNullOrWhiteSpace(item.name) || item.keys==null)throw new Exception();
                    presets.Add(item);preset.Items.Add(item.name);
                }
            }
        } catch {warning="Eigene Presets konnten nicht vollständig gelesen werden.";}
        preset.SelectedIndexChanged+=(s,e)=>{selection=presets[preset.SelectedIndex];ShowSelection(selection.name);};
        capture=AddButton("Kombination erfassen",318,190,298,()=>{
            pressed.Clear();chord.Clear();capturing=true;capture.Text="Erfassung läuft …";
            status.Text="Kombination gemeinsam drücken und vollständig loslassen.";
        });
        chosen=AddLabel("Auswahl: —",22,240,590,36);
        AddButton("Keine Taste senden",22,285,180,()=>{
            selection=new Shortcut {enabled=false,modifier=0,keys=new int[0],label="Keine Taste senden"};
            ShowSelection("Keine Taste senden (Audio bleibt aktiv)");
        });
        AddButton("Eigenes Preset speichern",215,285,220,SavePreset);
        AddButton("Auf Gerät schreiben",22,340,240,()=>{
            if(selection==null)throw new Exception("Bitte zuerst eine Kombination auswählen.");
            var actual=Backend<Shortcut>("save",selection);
            current.Text="Auf dem Gerät: "+actual.label;
            status.Text="Dauerhaft gespeichert und vom Gerät zurückgelesen.";
        });
        AddLabel("PTT hält die Kombination gedrückt; Loslassen gibt alle Tasten frei.",22,390,595,25);
        AddLabel("Fn und vom System reservierte Kürzel sind nicht frei erfassbar.",22,415,595,25).ForeColor=Color.DimGray;
        Shown+=(s,e)=>{Safe(ReadStatus);if(warning!=null)status.Text=warning;};
        Deactivate+=(s,e)=>{if(capturing) {EndCapture();status.Text="Erfassung abgebrochen: Fenster hat den Fokus verloren.";}};
        FormClosed+=(s,e)=>Application.RemoveMessageFilter(this);
        Application.AddMessageFilter(this);
    }
    void Safe(Action action) {try {action();}catch(Exception e){status.Text=e.Message;}}
    void ShowSelection(string label) {chosen.Text="Auswahl: "+label;}
    Label AddLabel(string text,int x,int y,int w,int h) {
        var c=new Label {Text=text};c.SetBounds(x,y,w,h);Controls.Add(c);return c;
    }
    Button AddButton(string text,int x,int y,int width,Action action) {
        var c=new Button {Text=text};c.SetBounds(x,y,width,34);c.Click+=(s,e)=>Safe(action);Controls.Add(c);return c;
    }
    void AddPreset(string name,int modifier,params int[] keys) {
        presets.Add(new Shortcut {name=name,enabled=true,modifier=modifier,keys=keys});preset.Items.Add(name);
    }
    T Backend<T>(string command,object data=null) {
        if(command=="capture")return (T)(object)NativeHid.Capture((int[])data);
        using(var device=new NativeHid()) {
            if(command=="status")return (T)(object)device.Status();
            if(command=="save")return (T)(object)device.Save((Shortcut)data,pttButton.SelectedIndex+1);
            throw new Exception("Unbekannter Befehl.");
        }
    }
    void ReadStatus() {
        var r=Backend<DeviceStatus>("status");
        if(!r.dualConfig && pttButton.SelectedIndex==1)pttButton.SelectedIndex=0;
        pttButton.Enabled=r.dualConfig;
        selection=pttButton.SelectedIndex==1?r.config2:r.config;
        current.Text="Auf dem Gerät: "+selection.label;ShowSelection(selection.label);
        status.Text="Verbunden · "+(r.pairing?"Kopplungsmodus":r.paired?"gekoppelt":"nicht gekoppelt")+
            " · PTT "+(r.ptt?"gedrückt":"losgelassen")+
            (r.dualConfig?(r.senderButtons==0?" · Senderfähigkeiten noch unbekannt":
                r.senderButtons==2?" · Dual-PTT-Sender":" · Ein-Tasten-Sender"):" · ältere Empfängerfirmware");
    }
    void SavePreset() {
        if(selection==null)throw new Exception("Bitte zuerst eine Kombination auswählen.");
        using(var dialog=new Form {Text="Preset benennen",ClientSize=new Size(355,105),StartPosition=FormStartPosition.CenterParent,
            FormBorderStyle=FormBorderStyle.FixedDialog,MaximizeBox=false,MinimizeBox=false,Font=Font}) {
            var name=new TextBox();name.SetBounds(15,12,325,25);dialog.Controls.Add(name);
            var ok=new Button {Text="Speichern",DialogResult=DialogResult.OK};ok.SetBounds(220,55,120,32);
            dialog.Controls.Add(ok);dialog.AcceptButton=ok;
            if(dialog.ShowDialog(this)!=DialogResult.OK || String.IsNullOrWhiteSpace(name.Text))return;
            string text=name.Text.Trim();
            if(presets.Any(p=>String.Equals(p.name,text,StringComparison.OrdinalIgnoreCase)))throw new Exception("Dieser Presetname existiert bereits.");
            var item=new Shortcut {name=text,enabled=selection.enabled,modifier=selection.modifier,keys=selection.keys.ToArray()};
            var saved=presets.Skip(5).Concat(new[]{item}).ToArray();
            File.WriteAllText(PresetPath+".tmp",json.Serialize(saved),Encoding.UTF8);
            if(File.Exists(PresetPath))File.Replace(PresetPath+".tmp",PresetPath,null);
            else File.Move(PresetPath+".tmp",PresetPath);
            presets.Add(item);preset.Items.Add(text);preset.SelectedIndex=presets.Count-1;
            status.Text="Eigenes Preset auf diesem PC gespeichert.";
        }
    }
    void EndCapture() {capturing=false;capture.Text="Kombination erfassen";pressed.Clear();}
    public bool PreFilterMessage(ref Message m) {
        if(!capturing || !ContainsFocus)return false;
        bool down=m.Msg==0x100 || m.Msg==0x104;
        bool up=m.Msg==0x101 || m.Msg==0x105;
        if(!down && !up)return false;
        int vk=(int)m.WParam;
        long flags=m.LParam.ToInt64();
        if(vk==17)vk=(flags & 0x1000000)!=0?163:162;
        if(vk==18)vk=(flags & 0x1000000)!=0?165:164;
        if(vk==16)vk=((flags>>16)&255)==0x36?161:160;
        if(down) {pressed.Add(vk);chord.Add(vk);}
        else {
            pressed.Remove(vk);
            if(pressed.Count==0 && chord.Count>0) {
                EndCapture();
                Safe(()=>{
                    selection=Backend<Shortcut>("capture",chord.ToArray());ShowSelection(selection.label);
                    status.Text="Erfasst. Mit „Auf Gerät schreiben“ übernehmen.";
                });
            }
        }
        return true;
    }
    [STAThread] public static void Main(string[] args) {
        if(args.Length==2 && args[0]=="--diagnose") {
            try {using(var d=new NativeHid())File.WriteAllText(args[1],new JavaScriptSerializer().Serialize(d.Status()));}
            catch(Exception e){File.WriteAllText(args[1],e.ToString());Environment.ExitCode=1;}
            return;
        }
        Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
        Application.Run(new Configurator());
    }
}
