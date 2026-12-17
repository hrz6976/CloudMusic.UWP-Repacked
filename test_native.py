"""Execute the original and edited .NET Native x64 cookie decision with synthetic data.
No live account, Windows Store data or network is used. External .NET helpers are modeled.
"""
import sys
import struct
import unittest
import build
sys.path.insert(0, str(build.ROOT / "work/py"))
from unicorn import Uc, UC_ARCH_X86, UC_MODE_64, UC_HOOK_CODE
from unicorn.x86_const import (UC_X86_REG_RAX as AX, UC_X86_REG_RCX as CX,
    UC_X86_REG_RDX as DX, UC_X86_REG_R8 as R8, UC_X86_REG_R12 as R12,
    UC_X86_REG_RIP as IP, UC_X86_REG_RSP as SP, UC_X86_REG_RBP as BP)

U, A = "MUSIC_U", "MUSIC_A"
files = build.source()
old = files[build.DLL]
new = (build.OUTPUT / build.DLL).read_bytes()

def run(image, prior, response, anonymous=None, high_bit=True):
    cpu = Uc(UC_ARCH_X86, UC_MODE_64)
    base, table, entries, buckets, states = 0x100000,0x101000,0x102000,0x103000,0x104000
    cpu.mem_map(base,0x20000)
    cpu.mem_map(0xe80000,0x3000)
    cpu.mem_write(0xe80000,image[0xe80000-0x2800:0xe83000-0x2800])
    def put(a,v): cpu.mem_write(a,struct.pack("<Q",v))
    def read(a): return struct.unpack("<Q",cpu.mem_read(a,8))[0]
    labels = {0xb51f28:U,0xb51f50:A,0:None}
    def text(s):
        if s is None: return 0
        p = base + 0x6000 + 256*len(labels)
        labels[p] = s
        put(p+8,len(s))
        return p
    put(states+48,text(prior))
    put(states+56,text(anonymous))
    put(table+40,base)
    put(table+8,buckets if response else 0)
    put(table+16,entries)
    put(buckets+8,7)
    put(entries+8,len(response))
    cpu.mem_write(buckets+16,b"\xff"*28)
    hashes = {U:9,A:17,"MUSIC_R_T":5}
    for i,(key,value) in enumerate(response.items()):
        h=hashes[key]
        cpu.mem_write(buckets+16+(h%7)*4,struct.pack("<i",i))
        cpu.mem_write(entries+16+24*i,struct.pack("<IiQQ",h,-1,text(key),text(value)))
    cpu.reg_write(BP,base+0x18000)
    cpu.reg_write(SP,base+0x17fd0)
    cpu.reg_write(R12,states)
    cpu.reg_write(AX,table)
    # Start at ParseCookies' return. Compare the real x64 branch, including
    # both lookups, equality checks and the path which assigns cached tokens.
    events=[]
    def step(vm,pc,size,ctx):
        if pc in (0xe8138a,0xe821cc):
            events.append("commit" if pc==0xe8138a else "unchanged")
            vm.emu_stop()
            return
        if pc in (0xe80d95,0xe80e67,0xe80f77,0xe8104f,0xe81162,0xe81269):
            result=hashes[labels[vm.reg_read(DX)]] | (0x80000000 if high_bit else 0)
        elif pc in (0xe80e10,0xe80ee6,0xe80ff6,0xe810ce,0xe811e1,0xe812e8):
            result=int(labels[vm.reg_read(DX)]==labels[vm.reg_read(R8)])
        elif pc in (0xe80f30,0xe8111f):
            result=int(labels[vm.reg_read(CX)]!=labels[vm.reg_read(DX)])
        elif pc==0xe81134:
            assert vm.reg_read(CX)&255==1
            events.append("clear")
            put(states+48,text(""))
            put(states+56,text(""))
            result=0
        else:
            return
        vm.reg_write(AX,result)
        vm.reg_write(IP,pc+size)
    cpu.hook_add(UC_HOOK_CODE,step)
    try:
        cpu.emu_start(0xe80d69,0xe821e3,count=1000)
    except Exception as e:
        raise RuntimeError("Unexpected instruction at %x"%cpu.reg_read(IP)) from e
    assert events and events[-1] in ("commit","unchanged"),events
    return events,labels[read(states+48)],labels[read(states+56)]

class Cases(unittest.TestCase):
    def test_reproduce(self):
        for high in (True,False):
            for response in ({A:"guest"},{A:"guest","MUSIC_R_T":"time"}):
                self.assertEqual(run(old,"user",response,high_bit=high),(["clear","commit"],"","guest"))
                self.assertEqual(run(new,"user",response,high_bit=high),(["unchanged"],"user",None))

    def test_equivalence(self):
        for high in (True,False):
            for prior in (None, "", "user"):
                for response in ({U:"updated"},{U:"user"},{U:""},{U:"",A:"guest"},{U:"new",A:"guest"},{},{'MUSIC_R_T':'time'},{A:'guest'}):
                    if prior and A in response and U not in response:continue
                    with self.subTest(prior=prior,response=response,high=high):
                        self.assertEqual(run(old,prior,response,high_bit=high),run(new,prior,response,high_bit=high))
        self.assertEqual(run(new,"user",{U:""})[1],"")
        self.assertEqual(run(new,"user",{U:"updated"})[1],"updated")
        self.assertEqual(run(new,None,{A:"guest"})[2],"guest")
        self.assertEqual(run(new,"",{A:"guest"},"guest")[0],["unchanged"])

    def test_binary(self):
        self.assertEqual(build.patch(old),new)
        self.assertEqual(len(old),len(new))
        manifest = (build.OUTPUT / "AppxManifest.xml").read_bytes()
        self.assertEqual(manifest.replace(build.PUBLISHER, b"CN=Repacked Apps")
                         .replace(b'Version="' + build.VERSION + b'"', b'Version="1.4.1.0"'), files["AppxManifest.xml"])
        host=(build.OUTPUT/"NeteaseMusic.exe").read_bytes()
        self.assertEqual(host,(build.ROOT/"work/Player.exe").read_bytes())
        self.assertIn(b"RHBinder__ShimExeMain",host)
        self.assertNotIn("QrBuildStatus".encode("utf-16le"),host)
        self.assertNotIn("MusicQrLogin".encode("utf-16le"),host)
        self.assertIn("MusicQrPage".encode("utf-16le"),host)
        self.assertIn("CloudMusicAppearance".encode("utf-16le"),host)
        self.assertIn("自动（跟随系统）".encode("utf-16le"),host)
        self.assertNotIn("CloudMusic.UWP.ThemePreview".encode("utf-16le"),host)
        pri=(build.OUTPUT/"resources.pri").read_bytes()
        self.assertEqual(build.relabel(files["resources.pri"]),pri)
        self.assertEqual(len(pri),len(files["resources.pri"]))
        self.assertEqual(pri.count("扫一扫登录".encode("utf-16le")),2)
        for name,content in files.items():
            if name not in (build.DLL,"NeteaseMusic.exe","AppxManifest.xml","resources.pri"):
                self.assertEqual(content,(build.OUTPUT/name).read_bytes(),name)
        self.assertEqual(old[0xf63c90-0x2800:0xf63cce-0x2800],new[0xf63c90-0x2800:0xf63cce-0x2800])
        self.assertEqual(new[0xb4178c:0xb4178c+44].decode("utf-16le"),"https://music.163.com\0")
        for pc,label in [(0xe828a0,'expires'),(0xe828bb,'domain'),(0xe8293f,'path'),(0xe8295a,'max-age'),(0xe82978,'domain')]:
            offset=pc+7+struct.unpack_from("<i",new,pc+3-0x2800)[0]-0x1000
            length=struct.unpack_from("<I",new,offset+8)[0]
            self.assertEqual(new[offset+12:offset+12+2*length].decode("utf-16le"),label)
        with self.assertRaises(ValueError): build.patch(new)

if __name__=="__main__":
    unittest.main(verbosity=2)
