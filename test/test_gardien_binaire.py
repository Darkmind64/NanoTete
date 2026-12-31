# Execute le vrai binaire du gardien dans un Cortex-M33 emule (flash et ROM simulees) et verifie le lancement
# python3 test/test_gardien_binaire.py build   (depuis la racine, apres assemble.py ; pip install unicorn)
import struct,sys,subprocess,tempfile
from unicorn import *; from unicorn.arm_const import *
B=sys.argv[1] if len(sys.argv)>1 else 'build'; T=tempfile.mkdtemp()
img=open('nanotete_sniffer.bin','rb').read()
sym={l.split()[2]:int(l.split()[0],16) for l in subprocess.run(['arm-none-eabi-nm',B+'/gardien.elf'],capture_output=True,text=True).stdout.splitlines() if len(l.split())==3}
def lance(fl,nom):
    uc=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS); uc.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M33)
    uc.mem_map(0,0x10000); uc.mem_map(0x10000000,4<<20); uc.mem_map(0x20000000,0x84000)
    for a,s in((0x40000000,0x20000000-0),(0xd0000000,0x40000),(0xe0000000,0x100000)): uc.mem_map(a,s if a!=0x40000000 else 0x10000000)
    uc.mem_map(0x18000000,0x4000000)
    uc.mem_write(0x10000000,bytes(fl))
    # RAM : segments charges comme le ferait le demarrage (copy_to_ram)
    import tempfile
    subprocess.run(['arm-none-eabi-objcopy','-O','binary','--gap-fill','0',B+'/gardien.elf',T+'/g.bin'])
    out=subprocess.run(['arm-none-eabi-readelf','-lW',B+'/gardien.elf'],capture_output=True,text=True).stdout
    e=open(B+'/gardien.elf','rb').read()
    for l in out.splitlines():
        t=l.split()
        if t and t[0]=='LOAD':
            o,v,p,fs=[int(x,16) for x in t[1:5]]
            if v>=0x20000000 and fs: uc.mem_write(v,e[o:o+fs])
    # ROM : fonction de recherche en 0x16 -> 0x100 ; chaque code renvoie 0x200+16*n
    uc.mem_write(0x14,struct.pack('<HHHH',0,0x101,0x101,0x101)); codes=[]; jr=[]; uc.mem_write(0x2000,struct.pack('<II',0x2100,0)); uc.mem_write(0x2100,bytes(64))
    uc.mem_write(0x100,b'\x70\x47'*0x800); uc.mem_write(0x400e0000,b'\x70\x47'*128)
    res={}
    def hook(uc,ad,sz,u):
        if ad==0x100:
            c=uc.reg_read(UC_ARM_REG_R0); 
            if c not in codes: codes.append(c)
            uc.reg_write(UC_ARM_REG_R0,0x2000 if c==ord('F')|ord('D')<<8 else 0x201+16*codes.index(c))
        elif 0x200<=ad<0x1000:
            c=codes[(ad-0x200)//16]; n=chr(c&255)+chr(c>>8&255); r=[uc.reg_read(x) for x in(UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2)]
            if n=='RE': fl[r[0]:r[0]+r[1]]=b'\xff'*r[1]; uc.mem_write(0x10000000+r[0],b'\xff'*r[1]); jr.append(('efface',hex(r[0])))
            elif n=='RP':
                d=uc.mem_read(r[1],r[2]); x=bytes(a&b for a,b in zip(fl[r[0]:r[0]+r[2]],d)); fl[r[0]:r[0]+r[2]]=x; uc.mem_write(0x10000000+r[0],x); jr.append(('ecrit',hex(r[0])))
            elif n=='UB' or n=='RB': res['usb']=1; uc.emu_stop()
            else: jr.append((n,))
        elif 0x10000000<=ad<0x10400000: res['pc']=ad; uc.emu_stop()
    uc.hook_add(UC_HOOK_CODE,hook)
    def bad(uc,t,ad,sz,v,u): print('acces',hex(ad),'pc',hex(uc.reg_read(UC_ARM_REG_PC))); return False
    uc.hook_add(UC_HOOK_MEM_INVALID,bad)
    uc.reg_write(UC_ARM_REG_SP,0x20080000)
    try: uc.emu_start(sym['main']|1,0,count=0)
    except UcError as x: print('ERR',x,hex(uc.reg_read(UC_ARM_REG_PC)))
    q=struct.unpack('<I',uc.mem_read(sym.get('x',0) or 0x400d0034,4))[0]; w=struct.unpack('<I',uc.mem_read(0x400d8000,4))[0]; vt=struct.unpack('<I',uc.mem_read(0xe000ed08,4))[0]
    print(nom,'| pc',hex(res.get('pc',0)),'sp',hex(uc.reg_read(UC_ARM_REG_SP)),'primask',uc.reg_read(UC_ARM_REG_PRIMASK),'control',uc.reg_read(UC_ARM_REG_CONTROL),'atrans0',hex(q),'vtor',hex(vt),'usb',res.get('usb',0),'|',jr[-6:])
    return fl
fl=bytearray(b'\xff'*(4<<20)); fl[:len(img)]=img
a=img[0x4000:]; print('firmware : pile',hex(struct.unpack('<I',a[:4])[0]),'entree',hex(struct.unpack('<I',a[4:8])[0]))
lance(fl,'premiere installation')
import zlib
fl[0xA0000:0xA0000+len(a)]=a
def etat(seq,actif,essai): 
    b=struct.pack('<IIBBBBII',0x47415244,seq,actif,essai,0,0,len(a),zlib.crc32(a)); return b+struct.pack('<I',zlib.crc32(b))
fl[0x3F1000:0x3F1000+24]=etat(1,0,1)
for i in range(4): fl=lance(fl,'essai de B, demarrage %d'%(i+1))
lance(bytearray(b'\xff'*(4<<20)),'flash vide')
