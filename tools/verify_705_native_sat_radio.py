"""Native SAT publication -> OEM CI-V dispatcher -> OEM reply -> SAT ACK poll.

RF setters and unrelated board/UI helpers are explicit emulator boundaries.
This verifies the firmware's command/ownership path, not physical RF behavior.
"""
import argparse,json,struct
from pathlib import Path
from tools.verify_705_native_sat import guest,flash_bytes,sha
from tools.decode_705_main import decode_main
from tools.emulate_705 import call,arm,uc,STOP

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('folder',type=Path);a=p.parse_args();out=a.folder.resolve()
    r=json.loads((out/'build.json').read_text());sy=r['symbols'];region=r['region']
    dat=(out/f'705{region}140-SAT-REVIEW_ONLY.dat').read_bytes();_,image,_=decode_main(dat);flash=flash_bytes(dat)
    q=0x2038856c;t=0x20986000;rows=[]
    delta=244 if region=='J' else 0;libshift=-228 if region=='J' else 0
    dispatch=0x2001b894+delta
    for up,hz in [(0,437800246),(1,145989853)]:
        c=guest(image,flash);c.mem_write(q,bytes(0x104));c.mem_write(0x203800dd,bytes(0x20))
        c.mem_write(0x203800c9,b'\xff');c.mem_write(0x203eaad6,b'\xa4')
        c.mem_write(0x203e212f,b'\xa0');c.mem_write(0x203806f9,b'\0');c.mem_write(0x203806f4,b'\0')
        assert call(c,sy['civ_owned_up_begin'] if up else sy['civ_owned_rx_begin'],t,hz)==0
        assert c.mem_read(q+1,1)==b'\1' and c.mem_read(t,1)==b'\1'
        payload=bytes(c.mem_read(q+3,7));assert payload[:2]==bytes([0x25,up])
        assert int(payload[2:][::-1].hex())==hz
        mocks={};frequency_calls=[]
        ranges=[(0x2001af00+delta,0x2001ba7c+delta),(0x20023378+delta,0x20023448+delta),
                (0x20028a98+delta,0x20028cfc+delta),
                (0x2009045c+152*(region=='J'),0x20090474+152*(region=='J'))]
        def hook(cpu,pc,size,user):
            if pc==STOP:return
            if pc in (0x202c9034+libshift,0x202c9074+libshift):
                dst,src,n=[cpu.reg_read(reg) for reg in (arm.UC_ARM_REG_R0,arm.UC_ARM_REG_R1,arm.UC_ARM_REG_R2)]
                cpu.mem_write(dst,bytes(cpu.mem_read(src,n)));cpu.reg_write(arm.UC_ARM_REG_R0,dst)
            elif pc==0x202c914c+libshift:
                x,y,n=[cpu.reg_read(reg) for reg in (arm.UC_ARM_REG_R0,arm.UC_ARM_REG_R1,arm.UC_ARM_REG_R2)]
                cpu.reg_write(arm.UC_ARM_REG_R0,int(cpu.mem_read(x,n)!=cpu.mem_read(y,n)))
            elif pc==0x2001d4e4+delta:
                frequency_calls.append(dict(relative=up,bcd=bytes(cpu.mem_read(0x203892da,5)).hex()))
                cpu.reg_write(arm.UC_ARM_REG_R0,0)
            elif any(lo<=pc<hi for lo,hi in ranges):return
            else:
                mocks[hex(pc)]=mocks.get(hex(pc),0)+1;cpu.reg_write(arm.UC_ARM_REG_R0,0)
            cpu.reg_write(arm.UC_ARM_REG_PC,cpu.reg_read(arm.UC_ARM_REG_LR))
        h=c.hook_add(uc.UC_HOOK_CODE,hook)
        try:call(c,dispatch,instruction_limit=500_000)
        except ValueError as exc:
            raise AssertionError(dict(pc=hex(c.reg_read(arm.UC_ARM_REG_PC)),lr=hex(c.reg_read(arm.UC_ARM_REG_LR)),pending=c.mem_read(q+1,1)[0],reply=bytes(c.mem_read(q+0x83,8)).hex(),ready=c.mem_read(q+0x103,1)[0],mocks=mocks,frequency=frequency_calls)) from exc
        c.hook_del(h)
        assert frequency_calls,dict(mocks=mocks)
        reply=bytes(c.mem_read(q+0x83,4));assert reply==bytes.fromhex('e0a4fbfd'),(reply.hex(),mocks)
        assert c.mem_read(q+1,1)==b'\0'
        assert call(c,sy['civ_owned_poll'],t)==1
        assert c.mem_read(t,1)==b'\0' and c.mem_read(q+0x103,1)==b'\0'
        before=bytes(c.mem_read(q,0x104));c.mem_write(0x203800e9,b'\1')
        assert call(c,sy['civ_owned_rx_begin'],t,437800246)==0xffffffff
        assert bytes(c.mem_read(q,0x104))==before
        rows.append(dict(relative=up,requested=hz,payload=payload.hex(),reply=reply.hex(),ack_poll=1,
                         foreign_busy_refused=True,hardware_setter_mock=frequency_calls,other_boundary_mocks=mocks))
    result=dict(region=region,result_sha256=sha(dat),cases=rows,physical_rf_tested=False)
    (out/'radio-verification.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
