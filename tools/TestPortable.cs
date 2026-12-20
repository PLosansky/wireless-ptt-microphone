using System;
using System.Linq;
class TestPortable {
 static void Assert(bool value,string message){if(!value)throw new Exception(message);}
 static void Main(string[] args) {
  NativeHid.Trace=Console.WriteLine;
  var q=NativeHid.Capture(new[]{162,81});Assert(q.modifier==1 && q.keys.SequenceEqual(new[]{20}),"Ctrl+Q");
  var f=NativeHid.Capture(new[]{124});Assert(f.keys.SequenceEqual(new[]{104}),"F13");
  var empty=new Shortcut {enabled=false,modifier=0,keys=new int[0]};
  Assert(NativeHid.Packet(empty).Length==33 && NativeHid.Packet(empty)[2]==0,"disabled");
  Assert(NativeHid.Packet(f)[4]==104,"wire offset");
  var f14=NativeHid.Capture(new[]{125});Assert(f14.keys.SequenceEqual(new[]{105}),"F14");
  Assert(NativeHid.Packet(f14,2)[0]==5 && NativeHid.Packet(f)[0]==4,"independent report IDs");
  Assert(NativeHid.Packet(empty,2)[2]==0,"PTT2 audio only");
  bool rejected=false;
  try {NativeHid.Packet(new Shortcut {enabled=true,modifier=0,keys=new[]{4,4}});}catch{rejected=true;}
  Assert(rejected,"duplicates");
  Console.WriteLine("PASS: Ctrl+Q, F13/F14, disabled, both report formats, duplicate rejection");
  if(args.Length>0 && args[0]=="--hardware") {
   using(var device=new NativeHid()) {
    var before=device.ReadConfig();var after=device.Save(before);
    Assert(NativeHid.Packet(before).SequenceEqual(NativeHid.Packet(after)),"device roundtrip");
    Console.WriteLine("PASS: device read/write; original setting preserved");
    var status=device.Status();
    if(status.dualConfig) {
     var second=device.ReadConfig(2);var secondAfter=device.Save(second,2);
     Assert(NativeHid.Packet(second,2).SequenceEqual(NativeHid.Packet(secondAfter,2)),"PTT2 roundtrip");
     Assert(NativeHid.Packet(before).SequenceEqual(NativeHid.Packet(device.ReadConfig())),"PTT1 preserved");
     Console.WriteLine("PASS: independent PTT2 roundtrip; PTT1 preserved");
    }
   }
  }
 }
}
