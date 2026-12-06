"""Render actual native SAT and OEM font instructions with the local OpenVG model."""
import argparse,json,struct
from pathlib import Path
from tools.verify_705_native_sat import guest,flash_bytes,sha
from tools.decode_705_main import decode_main
from tools.emulate_705 import call,arm,SCRATCH
from tools.render_705_stock_row import TextSurface,png
from tools.replay_705_settings import attach_front_surface

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('folder',type=Path);a=p.parse_args();out=a.folder.resolve()
    r=json.loads((out/'build.json').read_text());sy=r['symbols'];region=r['region'];shift=228 if region=='E' else 0
    dat=(out/f'705{region}140-SAT-REVIEW_ONLY.dat').read_bytes();_,main,_=decode_main(dat);f=flash_bytes(dat)
    c=guest(main,f);surface=TextSurface(c,480,272,graphics_shift=shift)
    attach_front_surface(c,surface,double_buffered=True,graphics_shift=shift)
    c.mem_write(0x203808a0,struct.pack('<4I',0x18c00004,0x3a2584,0x18fa258c,0x6424))
    for instance,size in [(1,18),(4,10)]:
        assert call(c,0x20144f00+shift,instance,1,size,instruction_limit=2_000_000)==0
    ui=sy['ui'];c.mem_write(ui,struct.pack('<I',1));c.mem_write(0x204bab5d,b'\1')
    rows=['ISS / FM REPEATER IN RANGE','12:34:56 UTC  GPS FIX','AZ 105 EL +23  1306km','RX A 437.800.246','TX B 145.989.853 SPLIT','ISS pass: 4:32 left','CTCSS 67.0 Hz / priority 1','']
    for i,s in enumerate(rows):
        c.mem_write(SCRATCH,s.encode()+b'\0');call(c,sy['line'],i,SCRATCH)
    c.mem_write(SCRATCH,b'ISS 4:32\0');call(c,sy['satellite_display_text'],SCRATCH)
    call(c,sy['sat_frame'],instruction_limit=30_000_000,timeout_us=20_000_000)
    c.mem_write(0x20380cbc,b'\1')
    call(c,sy['sat_frame'],instruction_limit=30_000_000,timeout_us=20_000_000)
    assert struct.unpack('<I',c.mem_read(sy['painted_outputs'],4))[0]==3
    surface.select_target()
    assert any(surface.pixels[4*(86*480):]),'No visible native SAT panel pixels'
    (out/'native-panel.png').write_bytes(png(480,272,surface.pixels))
    text=[''.join(chr(g['key']) for g in event['glyphs']) for event in surface.events]
    assert any('ISS / FM' in s for s in text),text
    # Route native panel gestures and require STOP before CLOSE, then invalidate
    # both original LCD outputs so no SAT pixels persist in an incremental HOME.
    def touch(x,y,up=0):
        c.mem_write(0x203e1f23,bytes([up,x>>8,x&255,y>>8,y&255]))
        return call(c,sy['sat_touch'])
    c.mem_write(ui+4,struct.pack('<I',1))
    assert touch(20,40)==0 and struct.unpack('<I',c.mem_read(ui+8,4))[0]==0
    assert touch(20,251)==1 and struct.unpack('<I',c.mem_read(ui+8,4))[0]==1
    assert struct.unpack('<I',c.mem_read(ui,4))[0]==1
    touch(20,251,1);c.mem_write(ui+4,bytes(4));c.mem_write(ui+24,struct.pack('<I',1))
    assert touch(20,251)==1 and struct.unpack('<I',c.mem_read(ui,4))[0]==0
    for slot in [0,1]:
        c.mem_write(0x20380cbc,bytes([slot]));c.mem_write(0x20380c98,b'\0');call(c,sy['sat_prepare'])
        assert c.mem_read(0x20380c98,1)[0]&1
    assert struct.unpack('<I',c.mem_read(sy['painted_outputs'],4))[0]==0
    report=dict(region=region,result_sha256=sha(dat),text_runs=text,
                visible_pixels=sum(bool(a) for a in surface.pixels[3::4]),
                touch_stop_then_close=True,both_lcd_outputs_invalidated=True,
                render_model='OEM font instructions + software OpenVG boundary',physical_display_tested=False)
    (out/'render.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
