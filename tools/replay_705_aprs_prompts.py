"""Replay APRS editor captions against original J140/E140 keyboards (issue #68).

Run with arm-none-eabi-gcc on PATH:
    python3 -m tools.replay_705_aprs_prompts --j140 firmware/705J140.dat \
        --e140 firmware/705E140.dat --output .analysis/aprs-prompts

This builds the standalone APRS module, not a release firmware image. Inputs,
text acceptance, cancellation and header drawing execute original Icom code.
Only digitizer samples and graphics backends are supplied by the host.
"""

import argparse
from hashlib import sha256
import json
from pathlib import Path
from struct import pack, unpack

from tools.build_705_cw_sim import PICKER_ID, PICKER_REFERENCES, PICKER_STRIDE, PICKER_TABLE
from tools.emulate_705 import call, uc
from tools.probe_705_sstv_picture import branch
from tools.render_705_stock_row import coverage, png
from tools.replay_705_aprs_beacon import EDITOR_TEXT
from tools.replay_705_aprs_fm import load_aprs_panel, original_fm
from tools.replay_705_aprs_task import BASE, build_task, e140_rom
from tools.replay_705_settings import FRAME_DRAW, OPEN_MENU, UPDATE


NATIVE_MENU = 0x2082B040
# Field, expected caption, original length limit, accepted sample.
FIELDS = ((2, "To Callsign-SSID", 9, "DA6PG-7"),
          (1, "Message Text", 67, "Hello Bochum"),
          (3, "Beacon Comment", 43, "Portable station"),
          (4, "Quick Text", 32, None),  # Saving needs an SD-card fixture.
          (5, "Reply Text", 64, "Away from radio"),
          (6, "Reply To", 9, "DA6PG-5"))
KEYS = ("←", "→", "./@", "ABC", "DEF", "GHI", "JKL", "MNO", "PQRS", "TUV",
        "WXYZ", "AB⇔12", "CLR", "[", "AB", "]", "ENT")


def attach_keyboard_graphics(guest):
    """Model the native caret rectangle and its temporary rendering quality."""
    cpu, surface, rom = guest.cpu, guest.surface, guest.rom
    quality = 0x1202
    original_set_int = surface.handlers[rom(0x202631D2)]

    def bind(address, handler):
        address = rom(address)
        if address not in surface.handlers:
            cpu.hook_add(uc.UC_HOOK_CODE, surface.dispatch, begin=address, end=address)
        surface.handlers[address] = handler

    def set_int():
        nonlocal quality
        if surface.args(1)[0] != 0x1103:
            return original_set_int()
        _, quality = surface.args(2)
        assert quality in (0x1200, 0x1201, 0x1202)

    def get_int():
        assert surface.args(1) == (0x1103,)
        return quality

    def rectangle():
        handle, = surface.args(1)
        x, y, w, h = unpack("<4f", pack("<4I", *(surface.reg(f"S{i}") for i in range(4))))
        assert w > 0 and h > 0
        surface.paths[handle] = ((2, 4, 4, 4, 0), (x, y, x+w, y, x+w, y+h, x, y+h))
        return 0

    def draw_path():
        surface.note_draw()
        handle, mode = surface.args(2)
        assert mode == 2
        segments, coords = surface.paths[handle]
        sx, sy, tx, ty = surface.matrix()
        coords = tuple(v * (sx if i % 2 == 0 else sy) for i, v in enumerate(coords))
        r, g, b, a = surface.bound[mode]
        for pos, n in coverage(segments, coords, (tx, ty), surface.width, surface.height).items():
            surface.blend(4*pos, r, g, b, round(a*n/16))

    bind(0x202631D2, set_int)
    bind(0x20263260, get_int)
    bind(0x20263F06, rectangle)
    bind(0x20263878, draw_path)


def exercise(dat_path, output):
    output.mkdir(parents=True, exist_ok=True)
    dat = dat_path.read_bytes()
    images, european = load_aprs_panel(dat)
    rom = e140_rom if european else lambda address: address
    raw, symbols = build_task(output, european=european,
                             flags=("-Os", "-DAPRS_SLOT_UI", f"-DAPRS_NATIVE_MENU={NATIVE_MENU:#x}"))
    guest = original_fm(images, output, rom=rom)
    cpu, surface = guest.cpu, guest.surface
    attach_keyboard_graphics(guest)
    cpu.mem_map(BASE, 0x100000)
    cpu.mem_write(BASE, raw)
    cpu.mem_write(NATIVE_MENU, bytes(cpu.mem_read(rom(PICKER_TABLE), PICKER_ID*PICKER_STRIDE)))
    for address in PICKER_REFERENCES:
        cpu.mem_write(rom(address), pack("<I", NATIVE_MENU))
    for address, expected, symbol, opcode in (
            (0x20052FB0, 0xE92D401C, "aprs_reply_keyboard", 0xEA000000),
            (0x200F05F0, branch(0x200F05F0, 0x200EBDF4, 0xEB000000), "aprs_ui_navigation", 0xEB000000)):
        assert bytes(cpu.mem_read(rom(address), 4)) == pack("<I", expected)
        cpu.mem_write(rom(address), pack("<I", branch(rom(address), symbols[symbol], opcode)))

    caption = rom(0x202ED260)
    original_caption = bytes(cpu.mem_read(caption, 24))
    assert bytes(cpu.mem_read(unpack("<I", original_caption[8:12])[0], 8)) == b"Comment\0"
    constructors, evidence = [], []

    def observe_constructor(*_):
        constructors.append(surface.args(6))

    cpu.hook_add(uc.UC_HOOK_CODE, observe_constructor, begin=rom(0x20055A0C), end=rom(0x20055A0C))

    def invoke(name, *args):
        return call(cpu, symbols[name], *args, instruction_limit=2_000_000)

    def word(name):
        return unpack("<I", cpu.mem_read(symbols[name], 4))[0]

    def update():
        call(cpu, rom(UPDATE), instruction_limit=2_000_000)

    def restored():
        assert bytes(cpu.mem_read(caption, 24)) == original_caption
        assert word("editor_title_leased") == 0

    def draw(name, title):
        update()
        surface.events.clear()
        surface.select_target()
        call(cpu, rom(FRAME_DRAW), instruction_limit=12_000_000, timeout_us=10_000_000)
        labels = ["".join(chr(g["key"]) for g in event["glyphs"]).rstrip() for event in surface.events]
        assert labels[0] == title, (name, labels)
        assert tuple(label for label in labels[1:] if label in KEYS) == KEYS, (name, labels)
        (output / f"{name}.png").write_bytes(png(surface.width, surface.height, surface.pixels))
        evidence.append(dict(screen=name, title=title))

    def check_field(field, title, length, name):
        update()
        # The resident overlay polls this between input processing and drawing.
        assert invoke("aprs_ui_busy")
        draw(name, title)
        assert word("editing") == field and guest.state()["menu"] == 349
        args = constructors[-1]
        assert args[0:2] == (62, 0) and args[3:5] == (length, 2)
        assert args[5] == symbols["save_reply"]
        current = bytes(cpu.mem_read(caption, 24))
        assert current[:8] == original_caption[:8]
        assert current[12:16] == original_caption[12:16] and current[20:] == original_caption[20:]
        for offset in (8, 16):
            pointer, = unpack("<I", current[offset:offset+4])
            assert bytes(cpu.mem_read(pointer, len(title)+1)) == title.encode() + b"\0"

    def close_selector():
        call(cpu, rom(0x200CD828))
        invoke("aprs_ui_restore")
        restored()

    def cancel():
        guest.press_exit()
        update()
        if guest.state()["menu"] == 349:
            guest.click(229, 193, instruction_limit=2_000_000)
            update()
        assert guest.state()["menu"] != 349 and word("editing") == 0
        restored()
        close_selector()

    def accept(text, length):
        cpu.mem_write(EDITOR_TEXT, text.encode().ljust(length, b" "))
        guest.click(443, 194, instruction_limit=2_000_000)
        update()

    # Actual New Message action -> native recipient ENT -> native body ENT.
    cpu.mem_write(symbols["aprs_tx_enabled"], b"\1")
    invoke("open_messages")
    invoke("apply")
    check_field(2, "To Callsign-SSID", 9, "new-recipient")
    accept("DA6PG-7", 9)
    check_field(1, "Message Text", 67, "new-message")
    accept("Hello Bochum", 67)
    assert word("editing") == 0 and guest.state()["menu"] != 349
    restored()
    assert bytes(cpu.mem_read(symbols["recipient"], 8)) == b"DA6PG-7\0"
    assert bytes(cpu.mem_read(symbols["draft"], 13)) == b"Hello Bochum\0"
    close_selector()

    for language in (0, 1):
        cpu.mem_write(guest.language_address, bytes((language, language)))
        for field, title, length, _ in FIELDS:
            invoke("edit", field)
            update()
            # A second initialization must not save our borrowed pointers as originals.
            invoke("aprs_ui_keyboard")
            check_field(field, title, length, f"lang-{language}-field-{field}")
            cancel()

    cpu.mem_write(guest.language_address, bytes(2))
    for field, title, length, text in FIELDS:
        if text is None or field == 2:
            continue
        invoke("edit", field)
        check_field(field, title, length, f"save-field-{field}")
        accept(text, length)
        assert word("editing") == 0
        restored()
        close_selector()

    # Invalid callsigns stay in the same editor with the correct borrowed caption.
    invoke("edit", 2)
    update()
    accept("BAD!", 9)
    assert word("editing") == 2 and guest.state()["menu"] == 349
    assert word("editor_title_leased") == 1
    cancel()

    # Popup Reply can own a keyboard without owning any selector rows.
    invoke("edit", 1)
    update()
    assert word("leased") == 0 and word("editor_title_leased") == 1
    invoke("aprs_ui_restore")
    restored()
    cancel()

    # Reopening the unrelated native D-PRS editor still uses the original title.
    call(cpu, rom(OPEN_MENU), 349)
    draw("stock-comment-after-aprs", "Comment")
    restored()
    report = dict(region="E140" if european else "J140", dat_sha256=sha256(dat).hexdigest(),
                  module_sha256=sha256(raw).hexdigest(), module_bytes=len(raw),
                  screens=evidence, checks="PASS", scope="standalone APRS + original keyboard",
                  not_tested=["integrated release image", "physical radio", "Quick Text SD save"])
    (output / "verification.json").write_text(json.dumps(report, indent=2) + "\n")
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--j140", type=Path, required=True)
    parser.add_argument("--e140", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    for region, dat_path in (("J140", args.j140), ("E140", args.e140)):
        report = exercise(dat_path, args.output / region)
        print(f"{report['region']}: {report['checks']} ({len(report['screens'])} screens)", flush=True)


if __name__ == "__main__":
    main()
