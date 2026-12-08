"""Patch the MafiaII port executable for the Arabic UI.
1. LauncherController.en getter -> always false (launcher uses its Russian text slot).
2. GameImportController: every `lang.hasPrefix("ru")` -> true (same slot in the download screens).
3. Add LC_LOAD_DYLIB @executable_path/Frameworks/MafiaII-AR.dylib, which swaps that slot to Arabic.
The game's own language (m2IosChooseLanguage) is not touched."""
import struct,sys
from capstone import Cs,CS_ARCH_ARM64,CS_MODE_ARM
path=sys.argv[1]
d=bytearray(open(path,'rb').read())
BASE=0x100000000
def w(addr,word): struct.pack_into('<I',d,addr-BASE,word)
def rd(addr): return struct.unpack_from('<I',d,addr-BASE)[0]
EN_GETTER=0x100004890
assert rd(EN_GETTER)==0xD101C3FF, hex(rd(EN_GETTER))  # sub sp, sp, #0x70
w(EN_GETTER,0x52800000)    # mov w0, #0
w(EN_GETTER+4,0xD65F03C0)  # ret
HASPREFIX=0x106f287e0
lo,hi=0x100004000,0x100064dc4
md=Cs(CS_ARCH_ARM64,CS_MODE_ARM)
ins=list(md.disasm_lite(bytes(d[lo-BASE:hi-BASE]),lo))
n=0
for i,(a,s,m,o) in enumerate(ins):
    if m=='mov' and o=='w0, #0x7572':
        for a2,s2,m2,o2 in ins[i+1:i+8]:
            if m2=='bl' and o2=='#%#x'%HASPREFIX:
                w(a2,0x52800020)   # mov w0, #1
                n+=1; break
print('hasPrefix sites patched:',n)
assert n==40
# add load command
ncmds,sizeofcmds=struct.unpack_from('<II',d,16)
name=b'@executable_path/Frameworks/MafiaII-AR.dylib\0'
sz=(24+len(name)+7)&~7
cmd=struct.pack('<IIIIII',0xC,sz,24,2,0x10000,0x10000)+name
cmd+=b'\0'*(sz-len(cmd))
end=32+sizeofcmds
assert d[end:end+sz]==b'\0'*sz, 'no header room'
d[end:end+sz]=cmd
struct.pack_into('<II',d,16,ncmds+1,sizeofcmds+sz)
open(path,'wb').write(d)
print('load command added')
