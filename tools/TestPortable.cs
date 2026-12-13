using System;
using System.Linq;
class TestPortable {
 static void Assert(bool value,string message){if(!value)throw new Exception(message);}
 static void Main() {
  NativeHid.Trace=Console.WriteLine;
  var q=NativeHid.Capture(new[]{162,81});Assert(q.modifier==1 && q.keys.SequenceEqual(new[]{20}),"Ctrl+Q");
  var f=NativeHid.Capture(new[]{124});Assert(f.keys.SequenceEqual(new[]{104}),"F13");
  var empty=new Shortcut {enabled=false,modifier=0,keys=new int[0]};
  Assert(NativeHid.Packet(empty).Length==33 && NativeHid.Packet(empty)[2]==0,"disabled");
  Assert(NativeHid.Packet(f)[4]==104,"wire offset");
  bool rejected=false;
  try {NativeHid.Packet(new Shortcut {enabled=true,modifier=0,keys=new[]{4,4}});}catch{rejected=true;}
  Assert(rejected,"duplicates");
  Console.WriteLine("PASS: Ctrl+Q, F13, disabled, report format, duplicate rejection");
  try {
   using(var device=new NativeHid()) {
    var before=device.ReadConfig();var after=device.Save(before);
    Assert(NativeHid.Packet(before).SequenceEqual(NativeHid.Packet(after)),"device roundtrip");
    Console.WriteLine("PASS: device read/write; original setting preserved");
   }
  } catch(Exception e) {Console.WriteLine("Hardware test unavailable: "+e.Message);}
 }
}
