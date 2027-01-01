"""Stage the standalone EmmyLua language server with pinned upstream digests."""

import hashlib
import io
import platform
import sys
import tarfile
import urllib.request
import zipfile
from pathlib import Path

CHECKS = {
    "darwin-arm64.tar.gz": "335023043cbc9ad683a13b24eb79f709a370215daf53673276b9a9663df96504",
    "darwin-x64.tar.gz": "abc9cbe2e8d28624e0d441fa55055b1196f73251b034356d717b0e58b562f182",
    "linux-aarch64-glibc.2.17.tar.gz": "210535be13c31ceefcdd0f8451eb4c0d3d430887fc2c382eaf82484a9187220d",
    "linux-musl.tar.gz": "56c0c34494436817ba6aeb0964172d8e6522af6d1eea1c92e4c5bef55f03efc3",
    "linux-riscv64.tar.gz": "86dba7f834df7d392b7cea1193f835e60e041de9fd38e14162e7589f030e7e9d",
    "linux-x64-glibc.2.17.tar.gz": "9731ec340b1b40916555dcb31c1c539beee9fa184997962c9af250c42b316950",
    "linux-x64.tar.gz": "8f4096468da37654049169dc2e1283e7685348e5215cc144a27f9988befac590",
    "win32-arm64.zip": "f6f335f01fccca6f000a6240fb78c6fbab069230b1bb4347361ef3f64550390a",
    "win32-ia32.zip": "cbe4693e66447be56b4a8fd5450afc5be23e980deff3985668210a2e88541de4",
    "win32-x64.zip": "82efa133287f67be09e1a624d8efecd8063832ec2b9bf9279c37afc5f42118bd",
}


def stage(directory: Path) -> None:
    host = sys.platform
    arch = "arm64" if platform.machine().lower() in ("arm64", "aarch64") else "x64"
    if arch == "arm64" and host == "linux":
        arch = "aarch64-glibc.2.17"
    filename = f"{host}-{arch}" + (".zip" if host == "win32" else ".tar.gz")
    url = f"https://github.com/EmmyLuaLs/emmylua-analyzer-rust/releases/download/0.25.1/emmylua_ls-{filename}"
    with urllib.request.urlopen(url, timeout=120) as response:
        data = response.read()
    if hashlib.sha256(data).hexdigest() != CHECKS[filename]:
        raise ValueError("Unexpected EmmyLua distribution")
    directory.mkdir(parents=True, exist_ok=True)
    target = directory / ("emmylua_ls.exe" if host == "win32" else "emmylua_ls")
    if host == "win32":
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            target.write_bytes(z.read(next(x for x in z.namelist() if Path(x).name == target.name)))
    else:
        with tarfile.open(fileobj=io.BytesIO(data)) as archive:
            src = archive.extractfile(
                next(x for x in archive if x.isfile() and Path(x.name).name == target.name)
            )
            if src is None:
                raise ValueError("Missing EmmyLua executable")
            target.write_bytes(src.read())
        target.chmod(0o755)


if __name__ == "__main__":
    stage(Path(sys.argv[1]))
