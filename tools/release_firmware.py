# Prepares a Wi-Fi update: checks, signs and copies into the web page repository (fw folder).
#   1. raise GAD_FW_VERSION in firmware/gad/net.cpp (version x 100 + fix: 601 = 6.1, 700 = 7)
#   2. powershell -ExecutionPolicy Bypass -File tools\build_firmware.ps1      (without -Device)
#   3. python tools/release_firmware.py
#   4. commit and push ../gad-web
# The secret key is in ~/.gad/ota_key.pem: if it is lost, updates are possible only with the cable.
import hashlib, json, os, re, shutil, subprocess, sys

R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
BIN = os.path.join(R, "firmware/build/out/gad.ino.bin")
DST = os.path.join(R, "../gad-web/fw")
KEY = os.path.expanduser("~/.gad/ota_key.pem")

src = open(os.path.join(R, "firmware/gad/net.cpp"), encoding="utf-8").read()
v = int(re.search(r"#define GAD_FW_VERSION (\d+)", src).group(1))
data = open(BIN, "rb").read()

# The compiler paths contain the computer's user name: we cover it (same length)
# and redo the two ESP32 image checks: XOR of all the data and the final SHA-256.
def hide_user(img, user):
    img = bytearray(re.sub(re.escape(user), b"x" * len(user), bytes(img), flags=re.I))
    assert img[0] == 0xE9 and img[23] == 1, "image not recognized"
    pos, x = 24, 0xEF
    for _ in range(img[1]):
        n = int.from_bytes(img[pos + 4:pos + 8], "little")
        for b in img[pos + 8:pos + 8 + n]:
            x ^= b
        pos += 8 + n
    pos |= 15                                     # the check is the last byte of the 16-byte block
    assert len(img) == pos + 1 + 32, "image not recognized"
    img[pos] = x
    img[pos + 1:] = hashlib.sha256(img[:pos + 1]).digest()
    return bytes(img)

user = os.path.basename(os.path.expanduser("~")).encode()
assert hide_user(data, b"@@nobody@@") == data    # with no changes it must stay identical
data = hide_user(data, user)

# There must be no passwords or names inside: compared without showing anything
sec = open(os.path.join(R, "firmware/secrets.h"), encoding="utf-8").read()
for name, val in re.findall(r'^\s*#define\s+(GAD_MQTT_PASS\w*)\s+"([^"]*)"', sec, re.M):
    if len(val) >= 4 and val.encode() in data:
        sys.exit("STOP: the program contains a password (%s). Build without -Device." % name)
if user.lower() in data.lower():
    sys.exit("STOP: the program contains the computer's user name")
# The program must be the one just built for this version
if ("Firmware version %d" not in data.decode("latin1")):
    sys.exit("STOP: program not recognized")
newest = max(os.path.getmtime(os.path.join(R, "firmware/gad", f)) for f in ("net.cpp", "gad.ino", "swipe.h"))
if os.path.getmtime(BIN) < newest:
    sys.exit("STOP: the program is older than the code, rebuild")

sha = hashlib.sha256(data).hexdigest()
msg = "gad-fw:%d:%u:%s" % (v, len(data), sha)
openssl = shutil.which("openssl") or "C:/msys64/ucrt64/bin/openssl.exe"
for p in ("C:/msys64/ucrt64/bin/openssl.exe", "C:/Program Files/Git/usr/bin/openssl.exe", "C:/Program Files/Git/mingw64/bin/openssl.exe"):
    if not os.path.exists(openssl) and os.path.exists(p):
        openssl = p
sig = subprocess.run([openssl, "dgst", "-sha256", "-sign", KEY], input=msg.encode(), capture_output=True, check=True).stdout
os.makedirs(DST, exist_ok=True)
for f in os.listdir(DST):
    if re.fullmatch(r"gad-\d+\.bin", f):
        os.remove(os.path.join(DST, f))
with open(os.path.join(DST, "gad-%d.bin" % v), "wb") as f:
    f.write(data)
json.dump({"v": v, "size": len(data), "sha256": sha, "sig": sig.hex()}, open(os.path.join(DST, "manifest.json"), "w"))
print("Version %d ready: %d bytes" % (v, len(data)))
