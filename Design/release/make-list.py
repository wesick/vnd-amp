#!/usr/bin/env python3
"""Writes the signed list that the plugin's Update button reads.

make-list.py <version> <mac.zip> <windows.zip> <address the zips will be at> <private key> <output folder>
"""
import hashlib, json, pathlib, subprocess, sys

if len(sys.argv) != 7:
    sys.exit(__doc__)
version, mac, windows, address, key, out = sys.argv[1:]
entry = lambda f: {"url": f"{address.rstrip('/')}/{pathlib.Path(f).name}",
                   "sha256": hashlib.sha256(pathlib.Path(f).read_bytes()).hexdigest()}
target = pathlib.Path(out) / "vnd-amps.json"
target.write_text(json.dumps({"product": "VND AMPS", "version": version,
                              "mac": entry(mac), "windows": entry(windows)}, indent=2) + "\n")
subprocess.run(["openssl", "dgst", "-sha256", "-sign", key, "-out", f"{target}.sig", str(target)], check=True)
print(target)
