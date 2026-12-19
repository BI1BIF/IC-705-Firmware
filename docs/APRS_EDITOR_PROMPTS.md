# APRS keyboard prompts — issue #68

When composing a message, the recipient and body both used Icom's `Comment`
caption. The APRS editor now identifies each input:

| Input | Caption |
| --- | --- |
| Recipient | To Callsign-SSID |
| Message body / popup reply | Message Text |
| Beacon comment | Beacon Comment |
| Quick Text | Quick Text |
| Auto Reply text | Reply Text |
| Auto Reply filter | Reply To |

The stock keyboard, character sets, field limits and validation callbacks are
retained. A direct SSID dash key and invalid-callsign feedback remain separate
follow-ups from [issue #68](https://github.com/BI1BIF/IC-705-Firmware/issues/68).

## Caption ownership

The stock keyboard uses window 349 and caption record 327. Its English and
Japanese text pointers are at J140 `0x202ed268` / `0x202ed270`; the existing
regional source translation adds 224 for E140. Only those two pointers are
temporarily borrowed. Record flags and other captions are preserved. Both
language settings use the English APRS prompts, matching the APRS menus.

The original pointers are captured once, even if initialization repeats, and
restored when navigation leaves the keyboard. `aprs_ui_restore()` also restores
them before checking selector ownership, since popup replies can open a keyboard
without leasing selector rows. The resident busy poll retains ownership while
editing; otherwise it would restore `Comment` before the first draw.

## Reproduce the offline check

Baseline: public v1.10.0, commit `630090a0850b1193262a3745decac639363c4b6d`,
using each region's original Icom 1.40 DAT. An ARM bare-metal GCC/binutils
toolchain and its standard C headers must be on the compiler search path.
Python replay dependencies are `unicorn`, `pyelftools` and `capstone`.

```sh
python3 -m tools.replay_705_aprs_prompts \
  --j140 firmware/705J140.dat \
  --e140 firmware/705E140.dat \
  --output .analysis/aprs-prompts-final
```

The replay builds the standalone APRS ARM module and installs its keyboard and
navigation hooks over each original firmware in Unicorn. The host supplies
digitizer samples and software graphics, including the native caret rectangle.
The original keyboard code handles ENT, cancellation and header drawing.

Acceptance checks:

- New Message action → recipient → body → review, with the original ENT actions.
- All six captions rendered in both native language settings; original keyboard
  controls, length arguments and callback address retained.
- Reinitialization, cancel and reopen preserve the original caption pointers.
- Saving body, beacon comment, reply text and reply filter restores the caption;
  recipient acceptance is covered by the New Message flow.
- Invalid callsign stays in the recipient editor.
- Busy polling preserves the caption; explicit cleanup restores it even without
  selector ownership. Omitting the busy guard reproduces `Comment` on the first
  recipient screen and fails the replay.
- Reopening the unrelated native comment editor displays `Comment`; the full
  original 24-byte caption record is restored.

2026-12-19 result: **J140 PASS and E140 PASS, 19 rendered screens per region**,
using ARM GCC 15.3.1 and Unicorn 2.1.4. Machine-readable evidence and PNGs are in
`.analysis/aprs-prompts-final/{J140,E140}/`; each report records input and module
SHA-256 digests.

These are standalone APRS / native UI checks. Integrated release images, physical
LCD and radio operation, and Quick Text saving to a physical SD card still need
acceptance. No release firmware, DAT or version bump is included.
