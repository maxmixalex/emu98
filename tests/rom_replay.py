#!/usr/bin/env python3
"""Opt-in, pixel-exact regression against an owned, separately supplied flash dump."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import time

EXPECTED_ROM = 'd1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac'
FRAMES = {
    '00-menu.raw': '6f2ff20f393a3e2914a94b433a64e56b7f1e9ac7c397c959a45038b35dad2c77',
    '05-result.raw': '7e8f86f0e8727b107f12d44c5b40e8313344c2166618db06ced7e6b53d0b9998',
    '15-system.raw': '7e7cac6b848623cb45c3d662058d563afefa33ada5d6401239fc0b2b118f5ad6',
    '16-version.raw': 'e96afac04b780a7442a2d2e598dfa9bbd341f6c96281a9cc5b7979a52d4e3c43',
    '18-lang.raw': '44735363c2c92e644c6fe94d7d4ed88052f4714edbcdb2a504c1c4a399b39fb5',
    '26-storage.raw': 'e16863571459c546d8f7070815a990b8df67207f7bf807b54fce5b8b9a703098',
    '33-roadstar.raw': 'ad1e4ec55bab5f0731918162157d9770ab89d3fa5877c62c3180e2dc6865e286',
}

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe', required=True, type=Path)
    parser.add_argument('--rom', required=True, type=Path)
    parser.add_argument('--nor-timed', action='store_true')
    args = parser.parse_args()
    rom, exe = args.rom.resolve(), args.exe.resolve()
    if sha(rom) != EXPECTED_ROM:
        parser.error('This golden set is for a single verified 2.05 flash image; supply the correct privately owned baseline.')
    with tempfile.TemporaryDirectory(prefix='emu98-regression-') as directory:
        start = time.perf_counter()
        result = subprocess.run([str(exe), str(rom), *(['--nor-timed'] if args.nor_timed else []), '--replay', str(Path(__file__).with_name('baseline.replay').resolve())], cwd=directory, capture_output=True, text=True, timeout=120)
        # The archived Go strict model also rejects Roadstar at the same PC:
        # byte write to offset 0, not a valid aligned x16 NOR command. This
        # is a known unsupported workload, not a passing strict Roadstar test.
        expected_frames = FRAMES
        records = [json.loads(line) for line in result.stdout.splitlines()]
        if args.nor_timed:
            assert result.returncode == 1, 'strict Roadstar outcome changed; inspect before updating baseline'
            fault = json.loads(result.stderr.strip().splitlines()[-1])
            assert fault['state']['pc'] == '800554fe'
            assert 'expected mapped aligned x16 command (offset=0 width=1 value=1)' in fault['fault']
            assert fault['state']['nor']['rejected_commands'] == 1
            assert fault['state']['illegal'] == 0
            expected_frames = {k:v for k,v in FRAMES.items() if k != '33-roadstar.raw'}
            print('Roadstar strict mode: KNOWN UNSUPPORTED (same rejection as Go); not counted as pass')
        else:
            if result.returncode:
                raise RuntimeError(result.stderr)
            assert records[-1]['cycles'] == 529_000_000
            assert records[-1]['illegal'] == 0
        actual = {name: sha(Path(directory) / name) for name in expected_frames}
        for name, expected in expected_frames.items():
            print(f'{name}: {"PASS" if actual[name] == expected else "FAIL"} {actual[name]}')
        assert actual == expected_frames, 'LCD regression'
        assert sha(rom) == EXPECTED_ROM, 'input flash modified'
        print(f'{len(expected_frames)}/{len(expected_frames)} supported pixel-exact frames; {time.perf_counter()-start:.3f} s wall; input unchanged')

if __name__ == '__main__':
    main()
