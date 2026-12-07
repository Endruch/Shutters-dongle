import hashlib
import hmac
import json
import os
import secrets
import sys
import urllib.error
import urllib.parse
import urllib.request

KDF_ROUNDS = 50000


def request(url, data=None, headers=None, timeout=10):
    req = urllib.request.Request(url, data=data, headers=headers or {})
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            return resp.read().decode()
    except urllib.error.HTTPError as err:
        sys.exit("%s: HTTP %s %s" % (url, err.code, err.read().decode(errors="replace")))
    except OSError as err:
        sys.exit("%s: %s" % (url, err))


def ticket(base, password):
    mac = json.loads(request(base + "/api/info"))["mac"].lower()
    key = hashlib.pbkdf2_hmac("sha256", password.encode(), ("shuttersdongle:" + mac).encode(), KDF_ROUNDS).hex().encode()
    nonce = json.loads(request(base + "/api/auth/challenge"))["n"]
    cnonce = secrets.token_hex(16)
    proof = hmac.new(key, ("shuttersdongle-auth:%s:%s" % (nonce, cnonce)).encode(), hashlib.sha256).hexdigest()
    body = urllib.parse.urlencode({"n": nonce, "c": cnonce, "h": proof, "scope": "update"}).encode()
    reply = json.loads(request(base + "/api/auth/token", body, {"Content-Type": "application/x-www-form-urlencoded"}))
    expected = hmac.new(key, ("shuttersdongle-dongle:%s:%s:%s" % (nonce, cnonce, reply["t"])).encode(), hashlib.sha256).hexdigest()
    if not hmac.compare_digest(reply["p"], expected):
        sys.exit("the device at this address could not prove it is the dongle")
    return reply["t"]


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: ota_upload.py <host> <firmware.bin>; the password is read from DONGLE_PASSWORD")
    host, path = sys.argv[1], sys.argv[2]
    password = os.environ.get("DONGLE_PASSWORD")
    if not host or not password:
        sys.exit("set DONGLE_HOST and DONGLE_PASSWORD")
    base = "http://" + host
    with open(path, "rb") as f:
        image = f.read()
    boundary = "----ShuttersDongleFirmware"
    body = (
        '--%s\r\nContent-Disposition: form-data; name="fw"; filename="firmware.bin"\r\n'
        "Content-Type: application/octet-stream\r\n\r\n" % boundary
    ).encode() + image + ("\r\n--%s--\r\n" % boundary).encode()
    headers = {"Content-Type": "multipart/form-data; boundary=" + boundary, "Authorization": "Bearer " + ticket(base, password)}
    print("Uploading %s (%d bytes) to %s" % (path, len(image), host))
    reply = request(base + "/update", body, headers, timeout=180)
    print(reply)
    if not reply.startswith("OK"):
        sys.exit(1)


if __name__ == "__main__":
    main()
