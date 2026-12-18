"""Developer-only inspection of a built GUI, no process execution.

Usage: python tests/test_frontend_resources.py <frontend output directory>
"""
from pathlib import Path
import struct
import sys


def check(output):
    ico=(output/'launcher.ico').read_bytes(); exe=(output/'MafiaII-Coop.exe').read_bytes()
    u16=lambda data,at: struct.unpack_from('<H',data,at)[0]
    u32=lambda data,at: struct.unpack_from('<I',data,at)[0]
    assert u16(ico,0)==0 and u16(ico,2)==1 and u16(ico,4)==4
    frames={};offset=6+4*16
    for i,edge in enumerate((16,32,48,256)):
        w,h,colors,res,planes,bits,n,at=struct.unpack_from('<BBBBHHII',ico,6+i*16)
        assert (w,h,colors,res,planes,bits,at)==(edge%256,edge%256,0,0,1,32,offset)
        frame=ico[at:at+n];offset+=n;frames[edge]=frame
        assert len(frame)==40+edge*edge*4+edge*((edge+31)//32)*4 and not any(frame[40+edge*edge*4:])
        assert struct.unpack_from('<IIIHHI',frame)==(40,edge,edge*2,1,32,0)
        def rgb(x,y):
            p=40+((edge-y-1)*edge+x)*4
            b,g,r,a=frame[p:p+4]; assert a==255
            return (r,g,b)
        assert rgb(0,0)==rgb(edge-1,edge-1)==(19,20,23)
        if edge==256:
            # Known interior points of the original M, both bars and their gap.
            assert rgb(48,120)==(247,246,241)
            assert rgb(184,120)==rgb(220,120)==(157,39,53)
            assert rgb(204,120)==rgb(96,72)==(19,20,23)
    assert offset==len(ico)

    pe=u32(exe,0x3c); opt=pe+24
    assert exe[:2]==b'MZ' and exe[pe:pe+4]==b'PE\0\0' and u16(exe,pe+4)==0x14c
    assert u16(exe,opt)==0x10b and u16(exe,opt+68)==2 # PE32 GUI, not a stand-in console fixture
    sections=opt+u16(exe,pe+20)
    def file_at(rva,size):
        for i in range(u16(exe,pe+6)):
            at=sections+i*40;start,n,disk=struct.unpack_from('<III',exe,at+12)
            if start<=rva and rva+size<=start+n and disk+rva-start+size<=len(exe):return disk+rva-start
        raise ValueError('Resource not within a PE section')
    rs,rs_size=struct.unpack_from('<II',exe,opt+112);base=file_at(rs,rs_size);resources={}
    def walk(off,path):
        assert len(path)<3 and off+16<=rs_size
        entries=sum(struct.unpack_from('<HH',exe,base+off+12));assert off+16+entries*8<=rs_size
        for i in range(entries):
            name,child=struct.unpack_from('<II',exe,base+off+16+i*8);assert name<2**31
            if child&0x80000000:walk(child&0x7fffffff,path+(name,))
            else:
                assert len(path)==2 and child+16<=rs_size
                rva,size=struct.unpack_from('<II',exe,base+child);at=file_at(rva,size)
                assert path not in resources;resources[path]=exe[at:at+size]
    walk(0,())
    group=resources[(14,1)];assert group[:6]==ico[:6] and len(group)==6+4*14
    for i,edge in enumerate((16,32,48,256)):
        w,h,colors,res,planes,bits,size,icon_id=struct.unpack_from('<BBBBHHIH',group,6+i*14)
        assert (w,h,colors,res,planes,bits,size)==(edge%256,edge%256,0,0,1,32,len(frames[edge]))
        assert resources[(3,icon_id)]==frames[edge]
    expected=Path(__file__).resolve().parents[1]/'src/launcher/frontend.manifest'
    assert resources[(24,1)]==expected.read_bytes()
    print('PASS real x86 GUI: four original icon frames and exact asInvoker manifest embedded; GUI not executed')


if __name__=='__main__':
    if not __debug__ or len(sys.argv)!=2:raise SystemExit(__doc__)
    check(Path(sys.argv[1]))
