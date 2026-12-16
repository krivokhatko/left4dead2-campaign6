"""Validate the Windows player ZIP and standalone DLLs without executing them."""
import argparse
from hashlib import sha256
from pathlib import Path
import struct
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
FILES = {
    "Campaign6.exe": "build/windows-release/Campaign6.exe",
    "plugin/campaign6.dll": "build/campaign6.dll",
    "README.txt": "src/launcher/README.txt",
    "LICENSE": "LICENSE",
}
# Code signing requires one product name and one product version in all files of a build.
PRODUCT = "Campaign6"


def version_text(name, data, key):
    """Read one string of the version resource: key, zero padding, value."""
    mark = (key + "\0").encode("utf-16le")
    start = data.find(mark)
    if start < 0:
        raise ValueError(f"No {key} in {name}")
    start += len(mark)
    return data[start:start+128].decode("utf-16le", "replace").lstrip("\0").split("\0")[0]


def check_pe(name, data):
    """Check the format and the product name. Return the product version."""
    offset, = struct.unpack_from("<I", data, 60)
    if (data[:2] != b"MZ" or data[offset:offset+6] != b"PE\0\0L\x01"
            or data[offset+24:offset+26] != b"\x0b\x01"):
        raise ValueError(f"{name} is not a PE32 i386 executable")
    flags, = struct.unpack_from("<H", data, offset+22)
    if bool(flags & 0x2000) != name.endswith(".dll"):
        raise ValueError(f"Wrong DLL flag: {name}")
    if version_text(name, data, "ProductName") != PRODUCT:
        raise ValueError(f"Wrong product name: {name}")
    return version_text(name, data, "ProductVersion")


def verify(path, compare_build=False, plugins=False):
    with ZipFile(path) as package:
        prefix = "Campaign6-Windows/"
        if sorted(package.namelist()) != sorted(prefix + name for name in FILES):
            raise ValueError("Unexpected, missing or duplicate files in the Windows package")
        versions = set()
        for name, source in FILES.items():
            data = package.read(prefix + name)
            if compare_build and data != (ROOT / source).read_bytes():
                raise ValueError(f"{name} differs from the build")
            if name.endswith((".exe", ".dll")):
                versions.add(check_pe(name, data))
            elif not data.strip():
                raise ValueError(f"Empty file: {name}")
            print(sha256(data).hexdigest(), name)
        # The managed launcher embeds the SHA-256 of the exact plugin it loads.
        client = package.read(prefix + "plugin/campaign6.dll")
        pin = sha256(client).hexdigest().upper()
        if pin.encode("utf-16le") not in package.read(prefix + "Campaign6.exe"):
            raise ValueError("Launcher and plugin hashes do not match")
        if plugins:
            if (path.parent / "campaign6.dll").read_bytes() != client:
                raise ValueError("Standalone client differs from the player ZIP")
            server = (path.parent / "campaign6_server.dll").read_bytes()
            versions.add(check_pe("campaign6_server.dll", server))
            if server == client:
                raise ValueError("Server DLL is a copy of the client")
            print(sha256(server).hexdigest(), "campaign6_server.dll")
        if len(versions) != 1 or not all(versions):
            raise ValueError(f"Product versions differ or are empty: {sorted(versions)}")
        print(PRODUCT, versions.pop())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("zip", type=Path)
    parser.add_argument("--compare-build", action="store_true")
    parser.add_argument("--plugins", action="store_true", help="also check both DLLs next to the ZIP")
    options = parser.parse_args()
    verify(options.zip, options.compare_build, options.plugins)
