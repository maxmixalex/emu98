# Fetch the exact upstream dynamic-library build and corresponding source.
# No installer, driver or downloaded executable is run.
$ErrorActionPreference = 'Stop'
$root = Join-Path $env:RUNNER_TEMP 'emu98-libusb'
New-Item -ItemType Directory -Force $root | Out-Null
$base = 'https://github.com/libusb/libusb/releases/download/v1.0.30'
$binary = Join-Path $root 'libusb-1.0.30.7z'
$source = Join-Path $root 'libusb-1.0.30.tar.bz2'
Invoke-WebRequest "$base/libusb-1.0.30.7z" -OutFile $binary -TimeoutSec 120
Invoke-WebRequest "$base/libusb-1.0.30.tar.bz2" -OutFile $source -TimeoutSec 120
if ((Get-FileHash $binary -Algorithm SHA256).Hash.ToLowerInvariant() -ne '7fb1dfec805b97983763d7d0ae244320da12add1003d4249c96cc4d586398c79') { throw 'libusb binary checksum mismatch' }
if ((Get-FileHash $source -Algorithm SHA256).Hash.ToLowerInvariant() -ne 'fea36f34f9156400209595e300840767ab1a385ede1dc7ee893015aea9c6dbaf') { throw 'libusb source checksum mismatch' }
& 7z x $binary "-o$root/bin" -y
if ($LASTEXITCODE -ne 0) { throw 'libusb binary extraction failed' }
# Windows tar.exe previously stalled after the binary extraction. Keep the full
# verified source archive for distribution, and extract only the two required
# regular files with Python's portable bzip2/tar support (no symlinks or shell tar).
Write-Host 'Extracting verified libusb header and license'
$extract = @'
import sys
import tarfile
from pathlib import Path
archive, root = Path(sys.argv[1]), Path(sys.argv[2])
with tarfile.open(archive, "r:bz2") as bundle:
    for name in ("libusb-1.0.30/libusb/libusb.h", "libusb-1.0.30/COPYING"):
        member = bundle.getmember(name)
        if not member.isfile() or not 0 < member.size <= 1024 * 1024:
            raise ValueError(f"Unexpected source archive member: {name}")
        target = root / name
        target.parent.mkdir(parents=True, exist_ok=True)
        with bundle.extractfile(member) as source_file:
            target.write_bytes(source_file.read())
        print(f"Extracted {name} ({member.size} bytes)")
'@
$extract | python - $source $root
if ($LASTEXITCODE -ne 0) { throw 'libusb source extraction failed' }
Write-Host 'Locating upstream VS2022 x64 DLL and import library'
$dll = @(Get-ChildItem "$root/bin" -Recurse -File -Filter 'libusb-1.0.dll' | Where-Object {
    $_.FullName -match '[\\/]VS2022[\\/]MS64[\\/]dll[\\/]'
})
if ($dll.Count -ne 1) { throw 'Expected one upstream VS2022 x64 libusb DLL' }
$import = Join-Path $dll[0].DirectoryName 'libusb-1.0.lib'
$include = Join-Path $root 'libusb-1.0.30/libusb'
$license = Join-Path $root 'libusb-1.0.30/COPYING'
if (!(Test-Path $import) -or !(Test-Path "$include/libusb.h") -or !(Test-Path $license)) {
    throw 'Incomplete libusb SDK'
}
"EMU98_LIBUSB_INCLUDE_DIR=$include" >> $env:GITHUB_ENV
"EMU98_LIBUSB_LIBRARY=$import" >> $env:GITHUB_ENV
"EMU98_LIBUSB_DLL=$($dll[0].FullName)" >> $env:GITHUB_ENV
"EMU98_LIBUSB_SOURCE=$source" >> $env:GITHUB_ENV
"EMU98_LIBUSB_LICENSE=$license" >> $env:GITHUB_ENV
