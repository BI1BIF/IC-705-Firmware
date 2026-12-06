# Native SAT: memory, shared flash and recovery audit

Status: read-only audit of the exact PR candidates, 2026-12-06. No hardware
test, installation approval or physical recovery procedure is established.

## RAM accounting

The audit checks both heap/clear literals against decoded baseline and candidate
bytes, and bounds the linked image/state against the reserved interval.

| Bytes | E140 | J140 |
| --- | ---: | ---: |
| SAT reservation `[0x20800000, 0x2081f100)` | 127232 | 127232 |
| Actual reduction of original heap end | 127232 | 128672 |
| Linked code/state | 90732 | 90580 |
| Unused space within SAT reservation | 36500 | 36652 |
| Additional RTX task stack request | 16384 | 16384 |

J140 originally ends its heap at `0x2081f6a0`; the common reservation limit
leaves another 1440 bytes outside the allocator. The unused reservation is
**not available heap headroom**. Neither these totals nor a clean startup
establish that every original allocator/client respects the changed boundary.
The stack is a request to another original pool, not part of the reservation.
Available pool capacity and peak stack use still require measurement.

Before a hardware candidate: identify allocator initialization and all pools;
check hard-coded users of the removed range; measure simultaneous display,
audio, decoder and tracker demand; record allocation failures and stack peaks.
Address-like byte searches alone cannot exclude computed or indirect accesses.

## Physical shared flash placement

Do not confuse decoded A-payload offsets with physical NOR offsets. The existing
installer model maps A-payload `[0x600000:]` to physical NOR `[0xc00000:]`
(`tools/replay_705_stock_install.py`, `A_PREFIX` and `SHARED`).

| SAT component | E140 physical NOR interval | J140 physical NOR interval |
| --- | --- | --- |
| Loader / stream 0 | `[0xfa89b0, 0xfb0000)` | `[0xfa89b0, 0xfb0000)` |
| Stream 1 | `[0xfb7080, 0xfbcf23)` | `[0xfb7090, 0xfbcecf)` |

Both candidates touch the 64 KiB sectors at `0xfa0000` and `0xfb0000`.
These are shared sectors, not private copies in the two application slots.
The audit proves that the replaced bytes were FF in this exact baseline and
that all other decoded shared bytes are identical. It does **not** prove that
the physical updater preserves those bytes during erase/program interruption.
Sector addresses here are layout calculations, not a captured write trace.

Important rollback dependency: this candidate's main image references a loader
and compressed code in shared flash. An update from the alternate slot that
replaces these shared bytes with the public FF baseline could leave the retained
SAT slot unable to start. Byte preservation during the initial SAT build does
not solve this reverse-update dependency. That sequence must be explicitly
tested or the placement design changed before claiming A/B independence.

### Installed-writer replay result

This dependency is now reproduced in the virtual NOR model for **both regions
and both initial active slots** (eight writer executions total: forward and
reverse for each combination). The writer instructions come from installed
public BI1BIF for the forward update and installed SAT main for the reverse.
Each completed 16 MiB NOR array equals an independently constructed expected
layout. Both directions erase shared sectors `0xfa0000` and `0xfb0000`.
After the reverse public update, the retained SAT main is byte-identical but
both SAT shared spans are FF. The retained SAT slot is therefore missing its
loader/payload dependencies. Cold boot of that damaged dependency state has
not been executed; no hardware failure or recovery is claimed.

Evidence: [E140 writer trace](native-sat-review/E/update-trace.json),
[J140 writer trace](native-sat-review/J/update-trace.json).
The model supplies file/SPI NOR services and immediate cache/transfer completion;
it starts at the A-group writer, bypassing header/UI selection. These results
are a concrete **placement-design blocker**, not an installation certification.

## Recovery gates

Holding POWER to select an alternate slot is a potential rollback path only
while the bootstrap, selector, alternate main image and its shared dependencies
remain functional. It is not evidence of recovery from arbitrary NOR damage.
The stock bootstrap/erase probes in this repository exercise original stock
images; they do not establish recovery for this BI1BIF/SAT combination.

Required next evidence:

1. Resolve the reproduced shared-payload lifetime problem with the maintainer;
   retained SAT code must remain available, or slot incompatibility must be
   explicitly handled. Merely preserving the AB17 bootstrap is insufficient.
2. Extend the completed writer checks through preflight/UI selection and cold
   boot of both slots, including the reverse-update dependency failure.
3. Exercise interruption snapshots at shared-sector erase/program and selector
   boundaries. State the modeled hardware limits; simulation is not physical
   power-loss certification.
4. Obtain maintainer confirmation of the memory/flash design and a documented,
   physically tested recovery method for a non-booting unit. No ROM/USB/SD rescue
   mode or external-programmer access is assumed by this proposal.

Until these gates pass, do not prepare a user flash procedure. Later hardware
testing should start with a diagnostic build without frequency writes, record
memory/stack telemetry and test STOP/CLOSE before enabling Doppler control.

## Reproduce the byte audit

Use the dependencies and candidate builds described in [NATIVE_SAT_REVIEW](NATIVE_SAT_REVIEW.md):

```sh
python -m tools.audit_705_native_sat_layout .analysis/native-sat-pr/E \
  --stock /path/to/705E140.dat --output /tmp/sat-E-layout.json
python -m tools.audit_705_native_sat_layout .analysis/native-sat-pr/J \
  --stock /path/to/705J140.dat --output /tmp/sat-J-layout.json
python -m tools.trace_705_native_sat_update .analysis/native-sat-pr/E \
  --stock /path/to/705E140.dat --japan-stock /path/to/705J140.dat \
  --output /tmp/sat-E-update.json
python -m tools.trace_705_native_sat_update .analysis/native-sat-pr/J \
  --stock /path/to/705J140.dat --japan-stock /path/to/705J140.dat \
  --output /tmp/sat-J-update.json
```

Recorded results: [E140](native-sat-review/E/layout-audit.json),
[J140](native-sat-review/J/layout-audit.json). This audit does not execute an
updater or connect to a radio. Candidate firmware hashes remain unchanged.
