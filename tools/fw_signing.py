Import("env")

import base64
import os
import subprocess
import sys
import tempfile
from os.path import join

MAGIC = b"SDFWSIG1"
SPKI_P256_PREFIX = bytes.fromhex("3059301306072a8648ce3d020106082a8648ce3d030107034200")
PUBLIC_KEY = join(env.subst("$PROJECT_DIR"), "keys", "firmware_signing.pub.pem")


def fail(msg):
    sys.stderr.write("Firmware signing: " + msg + "\n")
    env.Exit(1)


def public_point():
    try:
        with open(PUBLIC_KEY) as f:
            lines = [l.strip() for l in f if l.strip() and not l.startswith("-----")]
    except OSError:
        fail(PUBLIC_KEY + " is missing")
    der = base64.b64decode("".join(lines))
    if len(der) != 91 or not der.startswith(SPKI_P256_PREFIX) or der[26] != 4:
        fail(PUBLIC_KEY + " is not an uncompressed P-256 public key")
    return der[26:]


def der_to_raw(sig):
    if sig[0] != 0x30:
        raise ValueError("not a DER signature")
    i = 2
    parts = []
    for _ in range(2):
        if sig[i] != 0x02:
            raise ValueError("not a DER signature")
        n = sig[i + 1]
        parts.append(sig[i + 2 : i + 2 + n].lstrip(b"\0").rjust(32, b"\0"))
        i += 2 + n
    return parts[0] + parts[1]


def openssl(*args):
    subprocess.run(["openssl", *args], check=True, stdout=subprocess.DEVNULL)


def sign(source, target, env):
    path = target[0].get_abspath()
    pem = os.environ.get("FW_SIGNING_KEY", "").strip()
    key_file = os.environ.get("FW_SIGNING_KEY_FILE", "").strip()
    if not pem and not key_file:
        if os.environ.get("GITHUB_ACTIONS") == "true":
            fail("FW_SIGNING_KEY is not set")
        print("Firmware signing: no key, the dongle will refuse this build as an update")
        return
    with tempfile.TemporaryDirectory() as tmp:
        if pem:
            key_file = join(tmp, "key.pem")
            with open(os.open(key_file, os.O_WRONLY | os.O_CREAT, 0o600), "w") as f:
                f.write(pem + "\n")
        sig_file = join(tmp, "sig.der")
        try:
            openssl("dgst", "-sha256", "-sign", key_file, "-out", sig_file, path)
            openssl("dgst", "-sha256", "-verify", PUBLIC_KEY, "-signature", sig_file, path)
        except (OSError, subprocess.CalledProcessError):
            fail("openssl could not sign, or the key does not match " + PUBLIC_KEY)
        with open(sig_file, "rb") as f:
            raw = der_to_raw(f.read())
    with open(path, "ab") as f:
        f.write(raw + MAGIC)
    print("Firmware signing: signed " + path)


def write_key_header():
    gen = join(env.subst("$BUILD_DIR"), "generated")
    os.makedirs(gen, exist_ok=True)
    point = public_point()
    body = "#pragma once\n#include <stdint.h>\n\nstatic const uint8_t FW_SIGN_KEY[65] = {%s};\n" % ", ".join("0x%02x" % b for b in point)
    path = join(gen, "fw_sign_key.h")
    try:
        with open(path) as f:
            if f.read() == body:
                return gen
    except OSError:
        pass
    with open(path, "w") as f:
        f.write(body)
    return gen


env.Append(CPPPATH=[write_key_header()])
env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", sign)
