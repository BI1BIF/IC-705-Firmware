"""Exercise the candidate's actual ARM loader, GPS adapter and QUICK entry.

This is bounded emulation, not an RF or physical installation certification.
Rendering, RTX task creation and deferred UI entry are explicit boundary mocks.
The original GPS NMEA parser and native SAT instructions run unchanged.
"""
import argparse
import json
from pathlib import Path
import struct
from tools.build_705_native_sat import baseline, BASE, SAT, sha
from tools.decode_705_main import decode_main,checked_group_a,decode_a_range
from tools.emulate_705 import machine,call,arm,uc,SCRATCH,STOP
from tools.replay_705_gps_inputs import nmea,GPS_MODE

def flash_bytes(dat):
    boot,_,_=decode_main(dat);_,g=checked_group_a(dat)
    return bytes(boot)+bytes(decode_a_range(dat,g['offset']+65536,g['end_exclusive']-g['offset']-65536,255))

def guest(main,flash,dirty=False):
    c=machine()
    if dirty:c.mem_write(0x20380000,b'\xa5'*(0x20840000-0x20380000))
    c.mem_write(BASE,bytes(main))
    c.mem_map(0x18000000,0x1000000,uc.UC_PROT_READ|uc.UC_PROT_EXEC)
    c.mem_write(0x18000000,flash[:0x600000])
    c.mem_write(0x18c00000,flash[0x600000:])
    c.reg_write(arm.UC_ARM_REG_SP,0x209ff000)
    c.reg_write(arm.UC_ARM_REG_C1_C0_2,0xf00000)
    c.reg_write(arm.UC_ARM_REG_FPEXC,0x40000000)
    c.emu_start(0x200052c9,0x200052a8,count=30_000_000)
    assert c.reg_read(arm.UC_ARM_REG_PC)==0x200052a8
    return c

def read_word(c,addr):return struct.unpack('<I',c.mem_read(addr,4))[0]
def write_word(c,addr,n):c.mem_write(addr,struct.pack('<I',n))
def cstring(c,addr,limit=128):return bytes(c.mem_read(addr,limit)).split(b'\0',1)[0].decode('ascii')

def verify(folder,stock):
    report=json.loads((folder/'build.json').read_text());region=report['region'];sy=report['symbols']
    data=(folder/f'705{region}140-SAT-REVIEW_ONLY.dat').read_bytes()
    assert sha(data)==report['result_sha256']
    original,_=baseline(region,stock.read_bytes())
    boot,main,_=decode_main(data);old_boot,old_main,_=decode_main(original)
    assert boot==old_boot
    flash=flash_bytes(data);old_flash=flash_bytes(original)
    cases=[]
    # Establish actual resource records, rather than treating arbitrary FF as free.
    at=0x600000;fonts=[]
    from tools.probe_705_fonts import inspect_font
    for _ in range(2):
        length=struct.unpack_from('<I',old_flash,at)[0];end=at+4+length
        assert flash[at:end]==old_flash[at:end]
        inspect_font(flash[at+4:end],'SAT Tracker')
        fonts.append(dict(offset=at,length=length,sha256=sha(flash[at+4:end])));at=end
    assert at==report['shared_spans'][0][0]
    assert flash[-16:]==old_flash[-16:]==b'SX4075 V1.00-000'
    for a,b in report['shared_spans']:assert old_flash[a:b]==b'\xff'*(b-a)
    # All pre-existing shared data (including BI1BIF's packed module and its
    # relocation trailer at 0x9b0000) must be bit-identical outside these spans.
    masked=bytearray(flash[0x600000:])
    for a,b in report['shared_spans']:masked[a-0x600000:b-0x600000]=old_flash[a:b]
    assert bytes(masked)==old_flash[0x600000:]
    cases.append('bounded font records and all existing shared resource bytes preserved')
    for dirty in [False,True]:
        c=guest(main,flash,dirty);ref=guest(old_main,old_flash,dirty)
        assert bytes(c.mem_read(SAT,len((folder/'native.bin').read_bytes())))==(folder/'native.bin').read_bytes()
        assert not any(c.mem_read(sy['__image_end'],sy['__memory_end']-sy['__image_end']))
        # Existing globals, APRS manager, FT workflow, SSTV and native menu copy.
        assert c.mem_read(0x20380000,SAT-0x20380000)==ref.mem_read(0x20380000,SAT-0x20380000)
        high=report['old_heap_end'];a=bytes(c.mem_read(high,0x20840000-high));b=bytearray(ref.mem_read(high,0x20840000-high))
        # This immutable literal belongs to the deliberate scatter-clear bound.
        assert read_word(c,0x20820404)==SAT and read_word(ref,0x20820404)==high
        struct.pack_into('<I',b,0x20820404-high,SAT)
        assert a==b,[(hex(high+i),a[i],b[i]) for i in range(len(a)) if a[i]!=b[i]][:24]
        assert read_word(c,report['heap_literal'])==SAT
        cases.append('dirty RAM startup' if dirty else 'zero RAM startup')
    shift=228 if region=='E' else 0
    c.reg_write(arm.UC_ARM_REG_R4,0x2038089c)
    c.emu_start(0x20104984+shift,0x20104984+shift+40,count=20)
    assert struct.unpack('<4I',c.mem_read(0x203808a0,16))==(0x18c00004,fonts[0]['length'],0x18fa258c,fonts[1]['length'])
    cases.append('OEM font initializer publishes unchanged bounded font spans')
    # Feed a complete original GPS parser, then read the native adapter.
    c.mem_write(GPS_MODE,b'\1');call(c,0x20212e64+shift)
    for stamp in ['123454','123455','123456']:
        payload=f'GPRMC,{stamp}.00,A,5000.0000,N,01400.0000,E,0.0,000.0,061226,,,A'
        for b in nmea(payload):call(c,0x20212a34+shift,b)
    rc=call(c,sy['bi_clock'],SCRATCH)
    assert rc==0,(rc,bytes(c.mem_read(SCRATCH,8)).hex())
    assert struct.unpack('<H6B',c.mem_read(SCRATCH,8))==(2026,12,6,12,34,56,0)
    rc=call(c,sy['gps_read'],SCRATCH)
    assert rc==0,rc
    lat,lon,fix=struct.unpack('<ddi',c.mem_read(SCRATCH,20));assert abs(lat-50)<1e-8 and abs(lon-14)<1e-8 and fix==1
    cases.append('OEM NMEA -> native GPS position and UTC')
    # Execute the linked ARM SGP4/math runtime, not a host replacement.
    fixture=Path(__file__).resolve().parents[1]/'samples/sat/tests/fixtures/iss-historical.tle'
    l1,l2=[s for s in fixture.read_text().splitlines() if s.startswith(('1 ','2 '))]
    orbit,one,two,ident,look=0x20980000,0x20984000,0x20984100,0x20984200,0x20985000
    c.mem_write(one,l1.encode()+b'\0');c.mem_write(two,l2.encode()+b'\0');c.mem_write(ident,b'25544\0')
    assert call(c,sy['orbit_init_id'],orbit,one,two,ident,instruction_limit=5_000_000)==0
    from sgp4.api import Satrec
    import math
    ref=Satrec.twoline2rv(l1,l2);utc=int((ref.jdsatepoch+ref.jdsatepochF-2440587.5)*86400)
    args=[orbit,utc,*struct.unpack('<2I',struct.pack('<d',50.0)),
          *struct.unpack('<2I',struct.pack('<d',14.0)),*struct.unpack('<2I',struct.pack('<d',0.0)),437800000,145990000,look]
    assert call(c,sy['orbit_look_profile'],*args,instruction_limit=5_000_000)==0
    az,el,distance,rate,rx,tx=struct.unpack('<ddddii',c.mem_read(look,40))
    assert all(math.isfinite(x) for x in [az,el,distance,rate]) and 0<=az<=360 and -90<=el<=90
    assert 0<distance<15000 and abs(rx-437800000)<30000 and abs(tx-145990000)<30000
    cases.append('linked ARM SGP4 and Doppler execution')
    c.mem_write(0x203806f9,b'\1');write_word(c,0x20380714,437800000);c.mem_write(0x203806f4,b'\x80')
    assert call(c,sy['bi_radio_state'],SCRATCH)==0
    assert read_word(c,SCRATCH)==437800000 and c.mem_read(SCRATCH+9,1)==b'\1'
    c.mem_write(0x203806f9,b'\2');assert call(c,sy['bi_selected'])==0xffffffff
    cases.append('native radio state and unsupported VFO rejection')
    # QUICK's prior handler remains responsible for creating the original list.
    boundaries=[];deferred=[];created=[]
    def boundary(cpu,addr,size,user):
        if addr==report['previous']['quick']:
            boundaries.append('previous QUICK')
        elif addr==0x200cd7dc+shift:
            deferred.append(cpu.reg_read(arm.UC_ARM_REG_R0))
        elif addr==(0x202d48c1+(224 if region=='E' else 0))&~1:
            task=cpu.reg_read(arm.UC_ARM_REG_R0);created.append(list(struct.unpack('<4I',cpu.mem_read(task,16))))
            cpu.reg_write(arm.UC_ARM_REG_R0,1)
        else:boundaries.append(hex(addr))
        cpu.reg_write(arm.UC_ARM_REG_PC,cpu.reg_read(arm.UC_ARM_REG_LR))
    hooks=[]
    for address in [report['previous']['quick'],0x200cd7dc+shift,0x200cd828+shift,0x200f192c+shift,(0x202d48c1+(224 if region=='E' else 0))&~1]:
        hooks.append(c.hook_add(uc.UC_HOOK_CODE,boundary,begin=address,end=address))
    menu=0x2082b040;old_quick=bytes(c.mem_read(menu+72,72));count=old_quick[1]+1
    assert call(c,sy['sat_quick'],1,0xffff)==1 or boundaries
    assert boundaries[0]=='previous QUICK'
    assert c.mem_read(menu+72+1,1)[0]==count
    ids=read_word(c,menu+72+68);assert struct.unpack('<H',c.mem_read(ids+count*2,2))[0]==169
    row=menu+169*72;assert cstring(c,read_word(c,row+52))=='SAT Tracker'
    action=read_word(c,row+8);assert action==sy['sat_action']
    for _ in range(3):
        call(c,sy['sat_quick'],1,0xffff)
        assert c.mem_read(menu+72+1,1)[0]==count
        hidden=read_word(c,menu+72+20)
        assert call(c,hidden,count)==0
    cases.append('repeated QUICK opening has no duplicate/recursive wrapper')
    call(c,action,SCRATCH);assert deferred
    # APRS conflict must refuse task creation.
    write_word(c,sy['native_aprs_bound'],144800000);call(c,deferred[-1]);assert not created
    ui=sy['ui'];assert cstring(c,ui+32+64)=='Turn APRS and FT8/4 OFF'
    write_word(c,sy['native_aprs_bound'],0);c.mem_write(sy['native_ft_state'],b'\1')
    call(c,deferred[-1]);assert not created
    c.mem_write(sy['native_ft_state'],b'\0');call(c,deferred[-1]);assert len(created)==1 and created[0][3]==16384
    assert read_word(c,ui+4)==1
    write_word(c,sy['native_aprs_bound'],144800000);call(c,sy['sat_input']);assert read_word(c,ui+8)==1
    cases.extend(['QUICK chains prior handler and adds SAT','APRS and FT conflicts block startup','native RTX task descriptor','APRS conflict requests restore/stop'])
    for h in hooks:c.hook_del(h)
    # Execute the real worker twice. Only SD absence and the RTX wait boundary
    # are modeled; native wrappers, catalog error path and core reset all run.
    paths=[]
    def no_card(cpu,pc,size,user):
        path=cstring(cpu,cpu.reg_read(arm.UC_ARM_REG_R0));paths.append(path)
        assert path.startswith('C:\\IC-705\\SAT\\'),path
        cpu.reg_write(arm.UC_ARM_REG_R0,1)
        cpu.reg_write(arm.UC_ARM_REG_PC,cpu.reg_read(arm.UC_ARM_REG_LR))
    wait=(0x202d488c+(224 if region=='E' else 0))
    def wait_and_cancel(cpu,pc,size,user):
        write_word(cpu,ui+8,1)
        cpu.reg_write(arm.UC_ARM_REG_R0,0)
        cpu.reg_write(arm.UC_ARM_REG_PC,cpu.reg_read(arm.UC_ARM_REG_LR))
    c.hook_add(uc.UC_HOOK_CODE,no_card,begin=0x2023fec8+shift,end=0x2023fec8+shift)
    c.hook_add(uc.UC_HOOK_CODE,wait_and_cancel,begin=wait,end=wait)
    write_word(c,sy['native_aprs_bound'],0)
    for _ in range(2):
        write_word(c,ui,1);write_word(c,ui+4,1);write_word(c,ui+8,0)
        call(c,sy['worker'],instruction_limit=10_000_000,timeout_us=10_000_000)
        assert read_word(c,ui)==1 and read_word(c,ui+4)==0 and read_word(c,ui+24)==1
        assert read_word(c,ui+28)==1
    assert any(p.endswith('SAT.CFG') for p in paths) and any(p.endswith('SAT.TLE') for p in paths)
    cases.append('native SD wrapper, missing-cache STOP and repeat worker initialization')
    result=dict(region=region,cases=cases,passed=len(cases),result_sha256=sha(data),boot_unchanged=True,
                font_records=fonts,
                limitations=['Cross-version coexistence of shared resources not hardware tested','Physical installation/RF not tested','Display boundary rendering not yet visually verified','Native WLAN not implemented'])
    (folder/'arm-verification.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('folder',type=Path);p.add_argument('--stock',type=Path,required=True);a=p.parse_args();verify(a.folder.resolve(),a.stock.resolve())
if __name__=='__main__':main()
