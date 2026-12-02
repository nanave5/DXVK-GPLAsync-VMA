#!/usr/bin/env python3
import json, pathlib, struct, subprocess, sys, tempfile, shutil, tarfile
DLLS = ('d3d10core.dll','d3d11.dll','d3d8.dll','d3d9.dll','dxgi.dll')
def arch(p):
    b = p.read_bytes()
    def u16(o): return struct.unpack_from('<H', b, o)[0]
    def u32(o): return struct.unpack_from('<I', b, o)[0]
    def u64(o): return struct.unpack_from('<Q', b, o)[0]
    if b[:2] != b'MZ': raise ValueError(f'{p}: no MZ')
    pe=u32(60)
    if b[pe:pe+4] != b'PE\0\0': raise ValueError(f'{p}: no PE')
    machine=u16(pe+4); opt=pe+24; magic=u16(opt)
    if not u16(pe+22)&0x2000: raise ValueError(f'{p}: not a DLL')
    if machine==0x14c and magic==0x10b: return 'x86'
    if magic!=0x20b or machine not in (0x8664,0xa641): return hex(machine)
    # ARM64EC images may advertise AMD64 to the Windows loader. Check CHPE metadata.
    if u32(opt+108)>10:
        lc=u32(opt+112+10*8); sz=u32(opt+112+10*8+4)
        sections=opt+u16(pe+20)
        for i in range(u16(pe+6)):
            s=sections+40*i; va=u32(s+12); rawsize=u32(s+16); raw=u32(s+20)
            if va<=lc and lc-va+208<=rawsize and sz>=208:
                o=raw+lc-va
                if u32(o)>=208 and u64(o+200): return 'arm64ec'
    return 'x64' if machine==0x8664 else 'unverified-arm64ec'

def find(build, dll):
    matches=[p for p in build.rglob(dll) if p.is_file()]
    if len(matches)!=1: raise SystemExit(f'{dll}: expected one in {build}, got {matches}')
    return matches[0]

def package(mode, x86, wide, template, output):
    with tempfile.TemporaryDirectory() as td:
        root=pathlib.Path(td); (root/'system32').mkdir(); (root/'syswow64').mkdir()
        # Only copy known license files from trusted reference, never extract paths blindly.
        tarpath=root/'reference.tar'
        with tarpath.open('wb') as f: subprocess.run(['zstd','-dc',str(template)],stdout=f,check=True)
        with tarfile.open(tarpath) as t:
            profile=json.load(t.extractfile('profile.json'))
            if profile['type']!='DXVK' or 'Opt4' not in profile['versionName']: raise ValueError('Expected Opt4 reference WCP')
            for name in ('LICENSE-DXVK.txt','LICENSE-VMA.txt'):
                (root/name).write_bytes(t.extractfile(name).read())
        tarpath.unlink()
        files=[]
        for folder, build, expected in [('syswow64',x86,'x86'),('system32',wide,'arm64ec' if mode=='ARM64EC' else 'x64')]:
            for dll in DLLS:
                p=find(build,dll); actual=arch(p)
                if actual!=expected: raise ValueError(f'{p}: {actual}, expected {expected}')
                shutil.copyfile(p,root/folder/dll)
                files.append({'source':f'{folder}/{dll}','target':'${'+folder+'}/'+dll})
        profile.update(versionName=f'2.4.1-1-GPLAsync-VMA-Opt6-{mode}',versionCode=7,
            description=f'Opt4 source + Opt5/Opt6 build ({mode}); 32-bit DLLs remain x86.',files=files)
        (root/'profile.json').write_text(json.dumps(profile,indent=2)+'\n')
        output.parent.mkdir(parents=True,exist_ok=True)
        names=['profile.json','system32','syswow64','LICENSE-DXVK.txt','LICENSE-VMA.txt']
        raw=root/'output.tar'
        with tarfile.open(raw,'w') as t:
            for name in names: t.add(root/name,arcname=name)
        tmp=output.with_suffix('.tmp')
        subprocess.run(['zstd','-q','-f','-10',str(raw),'-o',str(tmp)],check=True)
        tmp.replace(output)
        print(output)
if __name__=='__main__':
    if len(sys.argv)==3 and sys.argv[1]=='inspect': print(arch(pathlib.Path(sys.argv[2])))
    elif len(sys.argv)==6 and sys.argv[1] in ('X86-X64','ARM64EC'):
        package(sys.argv[1],*map(pathlib.Path,sys.argv[2:]))
    else: raise SystemExit('pack.py MODE BUILD32 BUILD64 REFERENCE.wcp OUTPUT.wcp | inspect DLL')
