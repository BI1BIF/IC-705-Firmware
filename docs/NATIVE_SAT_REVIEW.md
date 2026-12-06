# Native SAT tracker — draft integration proposal

This proposal adds `QUICK → SAT Tracker` directly to BI1BIF. It does not
require an Apps menu, an ICAP loader, or an executable application on the SD
card. The unmodified public firmware cannot run this tracker: the native
integration requires a new firmware build.

**For architectural discussion and review, not for merging or flashing yet.**
The implementation targets the exact public **v1.8.1 E140/J140** artifacts
from commit `4855f7f0e35e0a34e552bc27798616457b81ada7`. No changes to the public
converter, release manifests, downloads, or release numbering are proposed.

## Proposed behavior

- Start from QUICK; run tracking in a separate RTX task and paint the lower
  native panel using the original Icom font/rendering functions.
- Use live GPS position and qualified GPS UTC, SGP4 propagation, pass planning,
  and FM cross-band profiles from `IC-705/SAT/SAT.CFG`.
- Read validated orbital data from `SAT.TLE` / `SAT.BAK` in the same folder.
  Update the cache on a PC with `samples/sat/tools/update_tle.py`.
- Capture original settings, use owned CI-V transactions for RX/TX frequency
  corrections, and attempt restoration on STOP. The tracker never starts PTT.
- Refuse startup while the native APRS frequency binding or FT session is
  active. A later conflict requests STOP. Detect the actual BI1BIF APRS binding,
  including its paused/off-channel state, rather than the factory GPS selector.
- Preserve restore failure/timeout as `RESTORE INCOMPLETE`, rather than treating
  it as an ordinary successful stop.

The small `Api` structure in `core/icap.h` is retained as a private interface
to the existing tracker core. It does not install an ICAP runtime. The core
comes from Podly27/sat-tracker-for-icom; provenance and licenses accompany it.
The external computer tracker developed separately is outside this proposal.

## Architecture requiring maintainer review

See the follow-up [memory and recovery audit](NATIVE_SAT_MEMORY_RECOVERY.md)
for regional heap accounting, physical shared-sector addresses and the
reverse-update dependency of a retained SAT slot.
Installed-writer replay now reproduces a blocker in both regions: a reverse
public update preserves the SAT main slot but erases its shared loader/payload.
The current placement must be resolved before hardware testing.

The builder validates input and target hashes before patching. The original
BI1BIF AB17 bootstrap is preserved byte for byte. It adds branch hooks for
QUICK, input, touch, frame preparation and panel drawing, chaining the existing
handlers. A startup loader restores the new code before the original scatter
initialization and then resumes all original descriptors from a private copy.

The current prototype reserves RAM `0x20800000–0x2081F100` and lowers both the
heap end and the original startup-clear boundary accordingly. The region is
127,232 bytes, even though the linked image/state uses less; the separate RTX
task requests a 16 KiB stack from the original stack pool. Reducing the heap
may affect other modes. **Full allocator/workload regression remains open.**

There is essentially no room to grow the compressed main image. A host-only
optimal LZSS parser keeps it within its existing extent. SAT code is compressed
into two bounded padding spans in shared flash: after the two length-bounded
TrueType records, and after the existing BI1BIF packed module and trailer.
Font hashes, their published lengths, all previous non-padding resource bytes,
and the final resource marker are checked. **This changes shared resources;
compatibility with the other boot slot still needs physical confirmation.**

These are prototype placement choices, not a request that maintainers accept
this layout unchanged. A preferred upstream memory/loader integration would
be welcome before hardware testing or release integration.

## Reproduce the evidence

Use the pinned base commit above, Python 3.9+, a host C compiler, and:

```sh
python3 -m venv .venv-sat
.venv-sat/bin/python -m pip install -r samples/sat/requirements-review.txt
.venv-sat/bin/python -m unittest discover -s samples/sat/tests -v
.venv-sat/bin/python -m unittest discover -s tests -p test_native_sat_lzss.py -v
```

Supply your own original regional Icom 1.40 DAT. For E140:

```sh
.venv-sat/bin/python -m tools.build_705_native_sat \
  --region E --stock /path/to/705E140.dat --output .analysis/native-sat-review/E
.venv-sat/bin/python -m tools.verify_705_native_sat \
  .analysis/native-sat-review/E --stock /path/to/705E140.dat
.venv-sat/bin/python -m tools.verify_705_native_sat_radio .analysis/native-sat-review/E
.venv-sat/bin/python -m tools.render_705_native_sat .analysis/native-sat-review/E
```

For Japan replace E with J and use `705J140.dat`. Verification runs only in
local emulation. The builder does not connect to a radio. Original firmware,
generated DAT files, compressed payloads and XOR download patches are excluded
from this proposal. Reproducible, source-only evidence summaries and rendered
previews are under [native-sat-review](native-sat-review/).

The build/ARM checks cover exact artifact hashes, memory limits, byte-exact
round-trip decoding, the startup loader with clean/dirty RAM, original GPS
NMEA parsing, original font initialization, linked ARM SGP4, repeated QUICK
entry, conflict guards and worker initialization. The CI-V check executes the
original dispatcher and reply/ACK path, while **RF setters and unrelated board/
UI services are mocked**. Rendering executes the original font code against
a **software OpenVG driver model**. These checks do not certify physical RF,
timing, MMU/cache behavior throughout normal operation, or the real display.

## Before this can become a release

- [ ] Agree on memory reservation and shared-flash placement with the maintainer.
- [ ] Test installation and both boot slots, including an older alternate slot.
- [ ] Measure heap/stack headroom and long-running task behavior on hardware.
- [ ] Validate an entire real pass, PTT boundaries, stale GPS/TLE, failed replies,
      cancellation and complete restoration/readback of original settings.
- [ ] Regress CW, SSTV, FT8/FT4, APRS, digital voice, ACARS and original controls.
- [ ] Decide whether/how to add native WLAN cache updates; currently PC/SD only.
- [ ] Route any eventual release through the repository's normal release process.

No radio has been flashed or tested for this proposal. Cache fixtures included
in tests are historical and must never be copied to the operational SD folder.
