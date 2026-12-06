"""Build a private native SAT integration against exact BI1BIF v1.8.1 bytes.

No device connection or flashing. Original regional DATs stay local. The output
is deliberately named REVIEW_ONLY until the integrated ARM checks pass.
Run with the project's Python providing ziglang, pyelftools and Unicorn.
"""
import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

from elftools.elf.elffile import ELFFile
from tools.decode_705_main import decode_main, checked_group_a, decode_a_range

ROOT=Path(__file__).resolve().parents[1]
CODE=ROOT/'samples/sat'
BASE=0x20005000
SAT=0x20800000
LIMIT=0x2081f100  # lowest regional reserved workflow address
PIN='4855f7f0e35e0a34e552bc27798616457b81ada7'
CORE='app catalog profile pass_status tle_network orbit gps civ_queue tiny sat_control tx_control radio_session'.split()

def sha(b): return hashlib.sha256(b).hexdigest()
def word(m,a): return struct.unpack_from('<I',m,a-BASE)[0]
def put(m,a,w): struct.pack_into('<I',m,a-BASE,w)
def branch_target(site,op):
    assert op>>24 in (0xea,0xeb)
    v=op&0xffffff
    return site+8+(v-(0x1000000 if v&0x800000 else 0))*4
def branch(site,target,call=False):
    v=target-site-8
    assert v%4==0 and -(1<<25)<=v<(1<<25)
    return (0xeb000000 if call else 0xea000000)|((v>>2)&0xffffff)

def baseline(region,stock):
    path=ROOT/'docs/converter'/('e140.json' if region=='E' else 'latest.json')
    cfg=json.loads(path.read_text())
    assert cfg['version']=='v1.8.1' and sha(stock)==cfg['stock']
    packed=(path.parent/cfg['patch']).read_bytes()
    assert sha(packed)==cfg['patchHash']
    delta=gzip.decompress(packed)
    assert len(stock)==len(delta)==cfg['size']
    dat=bytes(a^b for a,b in zip(stock,delta))
    assert sha(dat)==cfg['target']
    return dat,cfg

def toolchain(out):
    cache=out/'cache';cache.mkdir(exist_ok=True)
    env=os.environ.copy()
    env.update(ZIG_GLOBAL_CACHE_DIR=str(cache/'global'),ZIG_LOCAL_CACHE_DIR=str(cache/'local'))
    cc=[sys.executable,'-m','ziglang','cc','-target','arm-linux-musleabi','-mcpu=cortex_a9',
        '-mthumb','-mfloat-abi=softfp','-mfpu=neon']
    def run(args): subprocess.run(cc+list(map(str,args)),check=True,env=env,cwd=out)
    test=out/'toolchain.c';test.write_text('int main(void){return 0;}\n')
    run([test,'-static','-o',out/'toolchain.elf'])
    libs=[]
    for name in ['libc.a','libzigc.a','libcompiler_rt.a']:
        files=list((cache/'global').glob('o/*/'+name))
        assert len(files)==1,(name,files)
        libs+=files
    return run,libs

def compile_payload(out,region,main):
    shift=228 if region=='E' else 0
    sites={'prepare':0x2013c5e8+shift,'frame':0x2013d4a8+shift,'input':0x2007f1a4+(-152 if region=='E' else 0),
           'touch':0x2007f10c+(-152 if region=='E' else 0),'quick':0x200817dc+(-152 if region=='E' else 0)}
    prev={k:branch_target(a,word(main,a)) for k,a in sites.items()}
    # FT input's immutable literal identifies the current firmware's state block.
    # E and J share the installed FT extension layout in this public release.
    input_c=0x203688c0 if region=='E' else 0x20368360
    assert main[input_c-BASE:input_c-BASE+4]==bytes.fromhex('70b5444b')
    # LDR r4,[pc,#0x110] at entry+6 points to the native FT state block.
    assert main[input_c-BASE+6:input_c-BASE+8]==bytes.fromhex('444c')
    ft_state=word(main,input_c+0x118)
    assert 0x20360000<=ft_state<0x20380000
    highlight_site=0x200a25dc+shift
    highlight=branch_target(highlight_site,word(main,highlight_site))
    load=word(main,highlight+16)
    assert load==0xe59fc108  # LDR ip,[pc,#0x108], followed by LDR ip,[ip].
    aprs_bound=word(main,highlight+24+(load&0xfff))
    assert 0x202e0000<aprs_bound<0x20300000
    layout='#define NATIVE_MENU 0x2082b040u\n'
    layout+=f'#define NATIVE_FT_STATE {ft_state:#x}u\n#define PREVIOUS_QUICK {prev["quick"]:#x}u\n'
    layout+=f'#define NATIVE_APRS_BOUND {aprs_bound:#x}u\n'
    (out/'native_layout.h').write_text(layout)
    start,end=word(main,BASE+0x2e4),word(main,BASE+0x2e8)
    descriptors=main[start-BASE:end-BASE]
    assert len(descriptors)==(112 if region=='E' else 80)
    # Preserve the initial descriptor which the new bootstrap temporarily replaces.
    table='.section .rodata.sat_scatter,"a"\n.align 2\n.global sat_scatter_table,sat_scatter_end\nsat_scatter_table:\n'
    table+='\n'.join('.word '+','.join(hex(x) for x in struct.unpack_from('<4I',descriptors,i)) for i in range(0,len(descriptors),16))
    table+='\nsat_scatter_end:\n'
    (out/'scatter.S').write_text(table)
    run,libs=toolchain(out)
    flags=['-Oz','-ffunction-sections','-fdata-sections','-fno-stack-protector',
           '-fno-unwind-tables','-fno-asynchronous-unwind-tables','-fno-pic','-fno-builtin',
           '-DSAT_BI1BIF=1','-DISS_SAT_CONTROL=1','-DISS_TX_CONTROL=1',
           '-I'+str(CODE/'core'),'-I'+str(CODE/'vendor/sgp4'),'-I'+str(out)]
    if region=='J':flags+=['-DSAT_REGION_J=1']
    objs=[]
    for name in CORE:
        obj=out/('core-'+name+'.o');run(flags+['-c',CODE/'core'/(name+'.c'),'-o',obj]);objs.append(obj)
    sgp=(CODE/'vendor/sgp4/SGP4.c').read_text()
    assert sgp.count('if ((2 * pi / satrec->no_unkozai) >= 225.0)')==1
    sgp=sgp.replace('if ((2 * pi / satrec->no_unkozai) >= 225.0)','if (0 /* validated 80-110 minute FM profiles */)').replace("if (satrec->method == 'd')",'if (0 /* near earth only */)')
    (out/'sgp4.c').write_text(sgp)
    for name,src in [('core-sgp4',out/'sgp4.c'),('native',CODE/'native.c'),('hooks',CODE/'hooks.S'),('scatter',out/'scatter.S')]:
        obj=out/(name+'.o');run(flags+['-c',src,'-o',obj]);objs.append(obj)
    linker=f'''native_aprs_bound = {aprs_bound:#x};
native_ft_state = {ft_state:#x};
previous_frame = {prev['frame']:#x};
previous_input = {prev['input']:#x};
previous_prepare = {prev['prepare']:#x};
previous_touch = {prev['touch']:#x};
touch_consumed = {sites['touch']+4:#x};
SECTIONS {{
 . = {SAT:#x};
 .text : {{ KEEP(*(.rodata.sat_scatter)) *(.text .text.*) *(.rodata .rodata.*) }}
 .adapter_data : {{ *native.o(.data .data.*) }}
 .core_data : {{ . = ALIGN(4); __core_data = .; *(.data .data.*) __core_data_end = .; }}
 . = ALIGN(4); __image_end = .;
 .adapter_bss (NOLOAD) : {{ *native.o(.bss .bss.* COMMON) }}
 .core_bss (NOLOAD) : {{ . = ALIGN(8); __core_bss = .; *(.bss .bss.* COMMON) __core_bss_end = .; }}
 . = ALIGN(4); __memory_end = .;
 /DISCARD/ : {{ *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note*) }}
}}
ASSERT(__memory_end <= {LIMIT:#x}, "SAT memory overlaps BI1BIF workflow")
ASSERT(__core_data_end - __core_data <= 4096, "SAT reset data exceeds snapshot")
'''
    (out/'native.ld').write_text(linker)
    run(['-nostdlib','-static','-no-pie','-Wl,-T,'+str(out/'native.ld'),'-Wl,-e,sat_frame_bridge',
         '-Wl,--gc-sections','-Wl,--build-id=none',*objs,*libs,'-o',out/'native.elf'])
    with (out/'native.elf').open('rb') as f:
        elf=ELFFile(f)
        sy={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
        image=bytearray(sy['__image_end']-SAT)
        for section in elf.iter_sections():
            if section['sh_flags']&2 and section['sh_type']!='SHT_NOBITS' and section['sh_size']:
                a=section['sh_addr']-SAT
                assert 0<=a<=a+section['sh_size']<=len(image)
                image[a:a+section['sh_size']]=section.data()
    (out/'native.bin').write_bytes(image)
    # The table is referenced by the bootstrap, not the C linker call graph.
    assert 'sat_scatter_table' in sy
    return image,sy,sites,prev,run

def build(region,stock_path,out):
    out.mkdir(parents=True,exist_ok=True)
    dat,cfg=baseline(region,stock_path.read_bytes())
    boot,original,_=decode_main(dat);main=bytearray(original)
    image,sy,sites,prev,run=compile_payload(out,region,main)
    # Private experiment: bounded erased padding in shared resource sectors.
    # Placement remains REVIEW_ONLY until the resource access audit passes.
    loader_offset,stream_offset,split_offset,split_end=0x9a89b0,0x9a8bb0,(0x9b7080 if region=='E' else 0x9b7090),0x9bfff0
    flash_base=0x18600000;bootstrap_at=flash_base+loader_offset
    stream0=flash_base+stream_offset;boundary=flash_base+0x9b0000
    stream1=flash_base+split_offset
    host=out/'lzss-optimal'
    subprocess.run(['cc','-O3','-Wall','-Wextra','-Werror',str(ROOT/'tools/lzss_optimal.c'),'-o',str(host)],check=True)
    subprocess.run([str(host),str(out/'native.bin'),str(out/'native.lzss')],check=True)
    packed_image=(out/'native.lzss').read_bytes();cap=boundary-stream0
    assert cap < len(packed_image) <= cap+split_end-split_offset
    defs=dict(SAT_STREAM0=stream0,SAT_BOUNDARY=boundary,SAT_STREAM1=stream1,
              SAT_IMAGE_END=sy['__image_end'],SAT_MEMORY_END=sy['__memory_end'],
              SAT_SCATTER_PREVIOUS=sy['sat_scatter_table']-16,SAT_SCATTER_END=sy['sat_scatter_end'])
    (out/'native_boot.h').write_text(''.join(f'#define {k} {v:#x}\n' for k,v in defs.items()))
    (out/'boot.ld').write_text(f'SECTIONS {{ . = {bootstrap_at:#x}; .text : {{ *(.text*) }} /DISCARD/ : {{ *(.ARM.exidx*) *(.note*) }} }}')
    run(['-nostdlib','-static','-no-pie','-I'+str(out),'-Wl,-T,'+str(out/'boot.ld'),'-Wl,-e,sat_boot','-Wl,--build-id=none',CODE/'boot.S','-o',out/'boot.elf'])
    with (out/'boot.elf').open('rb') as f:raw=ELFFile(f).get_section_by_name('.text').data()
    assert len(raw)<=stream_offset-loader_offset
    desc=word(main,BASE+0x2e4);put(main,desc+12,bootstrap_at|1)
    # The public workflow's clear loop stops at its own reserved area. Lower
    # that bound and the native heap end together to reserve SAT code/BSS.
    clear_literal=0x203820e4
    old_limit=0x2081f100 if region=='E' else 0x2081f6a0
    assert word(main,clear_literal)==old_limit
    put(main,clear_literal,SAT)
    heap_literal=0x202d3b44 if region=='E' else 0x202d3a64
    assert word(main,heap_literal)==old_limit
    put(main,heap_literal,SAT)
    for kind,site in sites.items():
        put(main,site,branch(site,sy['sat_'+kind+'_bridge'],kind=='quick'))
    (out/'main.bin').write_bytes(main)
    # Decode the entire existing A image, preserving its boot/shared resources.
    _,group=checked_group_a(dat);offset=group['offset']+65536
    flash=bytes(boot)+bytes(decode_a_range(dat,offset,group['end_exclusive']-offset,boot[-1]))
    assert not flash[loader_offset:0x9b0000].strip(b'\xff')
    assert not flash[split_offset:split_end].strip(b'\xff')
    updated=bytearray(flash)
    updated[loader_offset:loader_offset+len(raw)]=raw
    updated[stream_offset:stream_offset+cap]=packed_image[:cap]
    updated[split_offset:split_offset+len(packed_image)-cap]=packed_image[cap:]
    subprocess.run([str(host),str(out/'main.bin'),str(out/'main.lzss')],check=True)
    stream=(out/'main.lzss').read_bytes()
    old_size=struct.unpack_from('<I',flash,65536)[0]
    assert len(stream)<=old_size, ('main compression exceeds original slot',len(stream),old_size)
    from tools.decode_705_main import lzss
    check,consumed=lzss(stream,len(main));assert bytes(check)==main and consumed==len(stream)
    struct.pack_into('<II',updated,65536,len(stream),len(main))
    updated[65544:65544+len(stream)]=stream
    updated[65544+len(stream):65544+old_size]=b'\xff'*(old_size-len(stream))
    end=len(updated)
    result=bytearray(dat);start=group['offset'];stop=group['end_exclusive']
    for i in range(65536,end):result[start+i]=updated[i]^((updated[i-1]+start+i-0x19)&255)
    result[stop:stop+16]=hashlib.md5(result[start:stop]).digest()
    rb,rm,_=decode_main(bytes(result));assert rb==boot and rm==main
    assert result[:start+65536]==dat[:start+65536] and result[stop+16:]==dat[stop+16:]
    (out/f'705{region}140-SAT-REVIEW_ONLY.dat').write_bytes(result)
    # Shareable output is an XOR delta; no original Icom firmware is committed.
    (out/'native-sat.xor.gz').write_bytes(gzip.compress(bytes(a^b for a,b in zip(dat,result)),mtime=0))
    report=dict(region=region,baseline_version=cfg['version'],baseline_commit=PIN,baseline_sha256=cfg['target'],
                result_sha256=sha(result),main_sha256=sha(main),boot_sha256=sha(boot),boot_unchanged=True,
                sites=sites,previous=prev,symbols=sy,bootstrap_at=bootstrap_at,
                shared_spans=[[loader_offset,0x9b0000],[split_offset,split_offset+len(packed_image)-cap]],
                heap_literal=heap_literal,clear_literal=clear_literal,old_heap_end=old_limit,
                code_bytes=len(image),memory_bytes=sy['__memory_end']-SAT,reserve_end=LIMIT,
                network='SD cache only; native WLAN adapter not enabled',physical_radio_tested=False,
                validation='Build verified; consult separate ARM/radio/render reports. REVIEW_ONLY')
    (out/'build.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in ('symbols','sites','previous')},indent=2))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--region',choices=['E','J'],default='E');p.add_argument('--stock',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    build(a.region,a.stock.resolve(),a.output.resolve())
if __name__=='__main__':main()
