"""Replay installed BI1BIF v1.8.1 A-group writer against virtual NOR only.

No radio connection. File service, SPI NOR and cache completion are models;
header/UI selection and physical timing are outside this bounded check.
"""
import argparse
import json
from pathlib import Path
from tools.build_705_native_sat import baseline, sha
from tools.verify_705_native_sat import flash_bytes
from tools.decode_705_main import decode_main
from tools.replay_705_stock_install import (
    update_a, european_update_rom, A_PREFIX, SELECTOR, SHARED, NOR_BYTES)


def trace(folder, stock, japan_stock):
    build = json.loads((folder/'build.json').read_text())
    region = build['region']
    public, _ = baseline(region, stock.read_bytes())
    candidate = (folder/f'705{region}140-SAT-REVIEW_ONLY.dat').read_bytes()
    assert sha(candidate) == build['result_sha256']
    _, public_main, _ = decode_main(public)
    _, candidate_main, _ = decode_main(candidate)
    rom = lambda pc: pc
    if region == 'E':
        # Translate addresses using unmodified original regional images, not
        # assumptions about patches in either installed main image.
        j, e = [bytes(decode_main(p.read_bytes())[1]) for p in (japan_stock, stock)]
        rom = european_update_rom(j, e)
    old, new = flash_bytes(public), flash_bytes(candidate)
    results = []
    for active_second in (False, True):
        initial = bytearray(b'\xff'*NOR_BYTES)
        initial[:A_PREFIX] = old[:A_PREFIX]
        initial[A_PREFIX:SELECTOR] = old[65536:A_PREFIX]
        initial[SHARED:SHARED+len(old)-A_PREFIX] = old[A_PREFIX:]
        if active_second:
            initial[SELECTOR:SELECTOR+16] = old[0x47e8:0x47f8]
        forward, fw = update_a(bytes(public_main), candidate, bytes(initial),
                               active_second=active_second, rom=rom)
        target = 65536 if active_second else A_PREFIX
        expected = initial.copy()
        expected[target:target+A_PREFIX-65536] = new[65536:A_PREFIX]
        expected[SHARED:SHARED+len(new)-A_PREFIX] = new[A_PREFIX:]
        expected[SELECTOR:SELECTOR+65536] = b'\xff'*65536
        if not active_second:
            expected[SELECTOR:SELECTOR+16] = new[0x47e8:0x47f8]
        assert forward == expected, 'forward full-NOR mismatch'
        reverse, rv = update_a(bytes(candidate_main), public, forward,
                               active_second=not active_second, rom=rom)
        expected_back = bytearray(forward)
        target_back = A_PREFIX if active_second else 65536
        expected_back[target_back:target_back+A_PREFIX-65536] = old[65536:A_PREFIX]
        expected_back[SHARED:SHARED+len(old)-A_PREFIX] = old[A_PREFIX:]
        expected_back[SELECTOR:SELECTOR+65536] = b'\xff'*65536
        if active_second:
            expected_back[SELECTOR:SELECTOR+16] = old[0x47e8:0x47f8]
        assert reverse == expected_back, 'reverse full-NOR mismatch'
        assert reverse[target:target+A_PREFIX-65536] == new[65536:A_PREFIX]
        removed = []
        for a, b in build['shared_spans']:
            lo, hi = a+0x600000, b+0x600000
            assert reverse[lo:hi] == b'\xff'*(hi-lo)
            removed.append([hex(lo), hex(hi)])
        results.append(dict(initial_active_slot='B' if active_second else 'A',
                            forward_complete_nor_matches=True, forward=fw,
                            reverse_complete_nor_matches=True, reverse=rv,
                            retained_sat_main_unchanged=True,
                            retained_sat_shared_dependencies_erased=removed))
    return dict(region=region, baseline_sha256=sha(public), candidate_sha256=sha(candidate),
                cases=results, physical_radio_tested=False,
                scope='Installed BI1BIF writer, A-group only, virtual file/NOR/cache services; no header/UI, cold boot or physical recovery proof',
                conclusion='Reverse public update retains SAT main but removes its shared loader/payload; retained SAT slot is not self-contained')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder', type=Path)
    p.add_argument('--stock', required=True, type=Path)
    p.add_argument('--japan-stock', required=True, type=Path)
    p.add_argument('--output', required=True, type=Path)
    a = p.parse_args()
    result = trace(a.folder, a.stock, a.japan_stock)
    a.output.parent.mkdir(parents=True, exist_ok=True)
    a.output.write_text(json.dumps(result, indent=2)+'\n')
    print(result['region']+': four writer replays passed; reverse update removes retained SAT dependencies')


if __name__ == '__main__':
    main()
