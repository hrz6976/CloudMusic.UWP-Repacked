"""Build the themed 1.4.1 x64 player with login fixes from a verified package."""
from pathlib import Path
from zipfile import ZipFile
from io import BytesIO
from hashlib import sha256
import struct
from urllib.request import urlopen

ROOT = Path(__file__).resolve().parent
UPSTREAM = "https://raw.githubusercontent.com/exp-3/CloudMusic.UWP-Repacked/b87037a537ee59edbc1bb97d12f0e10bc1290ceb/"
BUNDLE = ROOT / "Cloud.Music.UWP.Repacked-1.4.1.0_universal.appxbundle"
BUNDLE_SHA = "769344a900cf88ee2c6fa7cdea2c5794d34c0e3963cec969ae2b60efdf76ab7a"
DLL_SHA = "77e278099fd7ecbcce0acc3578d60ec28a2879e84d0bfd47797261f9d306b4d1"
OUTPUT = ROOT / "work/app"
DLL = "NeteaseMusic.dll"
PUBLISHER = b"CN=hrz6976.CloudMusic.UWP-Repacked"
VERSION = b"1.4.1.27"

def source():
    if BUNDLE.exists():
        data = BUNDLE.read_bytes()
    else:
        print("Downloading CloudMusic.UWP-Repacked 1.4.1.0 from exp-3...")
        with urlopen(UPSTREAM + BUNDLE.name, timeout=90) as response:
            data = response.read(45622604 + 1)
    if sha256(data).hexdigest() != BUNDLE_SHA:
        raise ValueError("Unexpected appxbundle; refusing to patch")
    if not BUNDLE.exists():
        BUNDLE.write_bytes(data)
    with ZipFile(BytesIO(data)) as bundle:
        with ZipFile(BytesIO(bundle.read("NeteaseMusic_1.4.1.0_x64.appx"))) as z:
            return {n: z.read(n) for n in z.namelist()
                    if n not in ("AppxSignature.p7x", "[Content_Types].xml", "AppxBlockMap.xml")
                    and not n.startswith("AppxMetadata/")}

def patch(original):
    if sha256(original).hexdigest() != DLL_SHA:
        raise ValueError("Only the verified 1.4.1 x64 DLL is supported")
    out = bytearray(original)

    def change(offset, before, after):
        if len(before) != len(after) or out[offset:offset+len(before)] != before:
            raise ValueError("Unexpected original data at " + hex(offset))
        out[offset:offset+len(before)] = after

    # Frozen String: original and replacement have the same aligned allocation.
    def literal(url):
        return struct.pack("<I",len(url)) + (url + "\0").encode("utf-16le")
    change(0xb41788, literal("http://music.163.com") + b"\0\0",
           literal("https://music.163.com"))

    # Cookie parser: Expires is already discarded before splitting on commas.
    # Reuse the duplicate inner predicate for Max-Age, with the existing
    # StringComparison.OrdinalIgnoreCase. Leave Path and Domain checks alone.
    change(0xe8295a - 0x2800, bytes.fromhex("48 8d 15 97 f8 cc ff"),
           b"\x48\x8d\x15" + struct.pack("<i", 0xbdac68 - 0xe82961))

    # SetCookies: this lookup is reached only if MUSIC_U is absent. A partial
    # anonymous update must not clear a populated user session. An explicit
    # MUSIC_U (including an empty one) still follows the original user path.
    # The original masked hash cannot be INT_MIN. Reuse the redundant signed
    # division overflow check. Calls, frame, GC safepoints and unwind info stay put.
    start = 0xe80f7a
    before = bytes.fromhex(
        "44 8b f0 41 0f ba f6 1f 48 8b 4f 08 4c 8b 41 08 "
        "41 81 fe 00 00 00 80 75 0a 41 83 f8 ff 0f 84 33 11 00 00 41 8b c6")
    code = bytes.fromhex(
        "25 ff ff ff 7f 44 8b f0 "  # eax &= int.MaxValue; r14d = eax
        "48 8b 4f 08 4c 8b 41 08 "  # original buckets + count
        "49 8b 54 24 30 "           # rdx = cached user cookie
        "48 85 d2 74 0a "           # null => proceed to original cdq/idiv
        "83 7a 08 00 0f 85")        # nonempty String.Length => normal early return
    code += struct.pack("<i", 0xe821cc - (start + len(code) + 4))
    change(start - 0x2800, before, code.ljust(len(before), b"\x90"))
    return bytes(out)

def relabel(data):
    # Only the two PhoneEntranceView.xbf variants. Same UTF-16 length, no
    # changes to the original button style, route or other providers.
    if sha256(data).hexdigest() != "12a3fd432fe704494b429e0beb403d6abdfff57a9e9fd8afe2e230193fd4971f":
        raise ValueError("Unexpected resource index")
    out = bytearray(data)
    for offset in (0x5b35a, 0x2f2d44):
        if data[offset:offset+10] != "手机号登录".encode("utf-16le"):
            raise ValueError("Login label not found")
        out[offset:offset+10] = "扫一扫登录".encode("utf-16le")
    return bytes(out)

def manifest(data):
    # Preserve every display name, resource reference, association and capability.
    identity = b'Publisher="CN=Repacked Apps" Version="1.4.1.0"'
    if data.count(identity) != 1:
        raise ValueError("Unexpected upstream identity")
    return data.replace(identity, b'Publisher="' + PUBLISHER + b'" Version="' + VERSION + b'"')

def build():
    host = ROOT / "work/Player.exe"
    if not host.is_file():
        raise FileNotFoundError("Run compile.cmd first or use the precompiled release.")
    files = source()
    files["NeteaseMusic.exe"] = host.read_bytes()
    files[DLL] = patch(files[DLL])
    files['resources.pri'] = relabel(files['resources.pri'])
    files['AppxManifest.xml'] = manifest(files['AppxManifest.xml'])
    files["QR-LICENSE.txt"] = (ROOT / "qr/LICENSE.txt").read_bytes()
    if OUTPUT.exists():
        for name,data in files.items():
            target = OUTPUT/name
            if not target.is_file() or target.read_bytes() != data:
                raise ValueError("App already exists with different files. Build into a clean directory.")
    else:
        OUTPUT.mkdir()
        for name,data in files.items():
            target = OUTPUT/name
            target.parent.mkdir(parents=True,exist_ok=True)
            target.write_bytes(data)
    print("Patched DLL", sha256(files[DLL]).hexdigest())
    print(OUTPUT/'AppxManifest.xml')

if __name__ == "__main__":
    build()
