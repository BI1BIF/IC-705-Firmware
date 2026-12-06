"""Read-only byte audit of a locally built SAT candidate; no radio access.

Offsets in the A payload are NOT physical NOR offsets. This audit checks
layout and unchanged bytes, not allocator workloads or updater execution.
"""
import argparse
import json
from pathlib import Path
from tools.build_705_native_sat import baseline, SAT, LIMIT, sha, word
from tools.verify_705_native_sat import flash_bytes
from tools.decode_705_main import decode_main


def audit(folder, stock):
    report = json.loads((folder / 'build.json').read_text())
    region = report['region']
    before, _ = baseline(region, stock.read_bytes())
    after = (folder / f'705{region}140-SAT-REVIEW_ONLY.dat').read_bytes()
    assert sha(after) == report['result_sha256']
    boot0, main0, _ = decode_main(before)
    boot1, main1, _ = decode_main(after)
    old, new = flash_bytes(before), flash_bytes(after)
    assert boot0 == boot1 and len(old) == len(new) == 0x9c0000
    assert SAT + report['memory_bytes'] <= LIMIT <= report['old_heap_end']
    for key in ('heap_literal', 'clear_literal'):
        assert word(main0, report[key]) == report['old_heap_end']
        assert word(main1, report[key]) == SAT
    spans = report['shared_spans']
    assert all(0x600000 <= a < b <= len(old) for a, b in spans)
    assert all(spans[i][1] <= spans[i+1][0] for i in range(len(spans)-1))
    masked = bytearray(new)
    physical = []
    for a, b in spans:
        assert old[a:b] == b'\xff' * (b-a)
        masked[a:b] = old[a:b]
        # A payload [0x600000:] maps to physical shared NOR [0xc00000:].
        lo, hi = a + 0x600000, b + 0x600000
        physical.append(dict(a_payload=[hex(a), hex(b)],
                             physical_nor=[hex(lo), hex(hi)],
                             sectors_64k=[hex(s) for s in range(lo & ~0xffff, hi, 0x10000)]))
    assert masked[0x600000:] == old[0x600000:]
    sectors = sorted({s for p in physical for s in p['sectors_64k']})
    return dict(region=region, candidate_sha256=sha(after), boot_unchanged=True,
                reservation_bytes=LIMIT-SAT,
                heap_reduction_bytes=report['old_heap_end']-SAT,
                excluded_regional_gap_bytes=report['old_heap_end']-LIMIT,
                linked_memory_bytes=report['memory_bytes'],
                reservation_unused_bytes=LIMIT-SAT-report['memory_bytes'],
                task_stack_request_bytes=16384,
                task_stack_is_additional=True, shared_spans=physical,
                shared_sectors_64k=sectors,
                existing_shared_bytes_unchanged=True,
                limitations=['No allocator workload or stack high-water measurement',
                             '64 KiB sectors describe layout, not observed updater writes',
                             'No alternate-slot execution or power-loss recovery proof',
                             'Unchanged boot bytes do not prove physical recovery'])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder', type=Path)
    p.add_argument('--stock', required=True, type=Path)
    p.add_argument('--output', required=True, type=Path)
    a = p.parse_args()
    result = audit(a.folder, a.stock)
    a.output.parent.mkdir(parents=True, exist_ok=True)
    a.output.write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
