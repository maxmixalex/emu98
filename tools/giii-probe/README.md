# Native GIII storage lifecycle probe

This freestanding original Add-in exercises the resident OS's BFile API rather than host-side storage injection. Build with `./build.sh`; `CROSS` can select a SuperH toolchain prefix (see the script). The resulting `E98PROBE.G1A` is not committed. Install it into a disposable emulator flash using ordinary MSC import. Enter the Add-in, press EXE to run the file test, and EXIT to return to the OS. The probe creates a new eight-byte `E98NAT.bin` containing `E98-GIII`, verifies its contents through BFile, and closes it. It refuses to overwrite an existing test file. The read-only exit path performs no file creation.

On Graph 35+E II OS 3.50, acknowledge any original diagnostic/confirmation screens after return, then reconnect USB. Verify that the file is exported byte-for-byte, import a second file, and cold restart to check both files persist. The original firmware and generated binaries are not included in this repository.
