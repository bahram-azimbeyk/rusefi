from pathlib import Path
import hashlib, re, shutil, struct, zlib, zipfile, sys, subprocess, json
root=Path(__file__).resolve().parents[2]
mode=sys.argv[1]
assert mode in ("native", "uart")
board=sys.argv[2] if len(sys.argv)>2 else "levin"
assert board in ("levin","levinlite2","levinpro2","levinpro3")
name=board+"_native" if mode=="native" else board
fw=root/'firmware'
full=(fw/'deliver/rusefi.bin').read_bytes()
app=(fw/'build/rusefi_crc32.bin').read_bytes()
assert full[0x8000:] == app, 'full/update application mismatch'
assert full[0x24:0x28] == b'BL09', 'bootloader marker mismatch'
stored,length=struct.unpack_from('<II',app,0x1c)
assert length == len(app)
assert stored == zlib.crc32(app[0x20:], zlib.crc32(app[:0x1c])), 'application CRC mismatch'
# Independently check every byte defined by Intel HEX (except patched CRC/size).
base=0
for line in (fw/'build/rusefi.hex').read_text().splitlines():
    raw=bytes.fromhex(line[1:]); assert sum(raw)%256==0
    n,addr,kind=raw[0],int.from_bytes(raw[1:3],'big'),raw[3]
    if kind==4: base=int.from_bytes(raw[4:6],'big')<<16
    elif kind==0:
        for i,v in enumerate(raw[4:4+n]):
            offset=base+addr+i-0x08008000
            if not 0x1c<=offset<0x24: assert app[offset]==v, hex(offset)
# Verify S-record update data is the same CRC-patched application.
srec={}
for line in (fw/'build/rusefi.srec').read_text().splitlines():
    if line[:2] not in ('S1','S2','S3'): continue
    raw=bytes.fromhex(line[2:]); assert sum(raw)%256==255
    width=int(line[1])+1; addr=int.from_bytes(raw[1:1+width],'big')
    for i,v in enumerate(raw[1+width:-1]): srec[addr+i]=v
assert bytes(srec[0x08008000+i] for i in range(len(app)))==app
ini=fw/('tunerstudio/generated/rusefi_'+name+'.ini')
text=ini.read_bytes().decode("latin-1")
assert 'GROUND SWITCH 1' in text
signature=re.search(r'^\s*signature\s*=\s*"([^"]+)"',text,re.M).group(1)
assert signature.encode() in app, 'INI firmware signature mismatch'

stack, reset = struct.unpack_from('<II',app)
assert 0x20000000 <= stack <= 0x20020000 or 0x10000000 <= stack <= 0x10010000
assert reset & 1 and 0x08008000 <= (reset & ~1) < 0x08008000+len(app)
print('Verified application CRC, full/HEX/SREC consistency, flash vectors, and INI signature.')
print('Signature:', signature)
print('Application bytes:', len(app), 'full image bytes:',len(full))

assert b'USB Console' in app, 'Native USB tuning channel missing'
subprocess.run([sys.executable,str(fw/'config/boards/levin/tests/check_ini.py'),str(ini),board],check=True,cwd=root)
base='a6d6d77b8876b5941c2ec12da8b28a00b9d7b538'
subprocess.run(['git','merge-base','--is-ancestor',base,'HEAD'],check=True,cwd=root)
# Independently verify that the requested runtime transport exists in the linked firmware.
assert b'Primary TS Channel' in app if mode=='uart' else b'Primary TS Channel' not in app
# --- Package = complete rusEFI console bundle for this board -----------------------------
# Layout matches firmware/bundle.mk: launcher at the root, console/ is the console's working dir,
# INI and firmware one level up (IniLocator / FindFileHelper look in "..").
out=root/'artifacts'/(board+'-'+mode+'-20260812')
if out.exists(): shutil.rmtree(out)
out.mkdir(parents=True)
source_commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip()
parts=signature.split('.')
target,sighash=parts[-2],parts[-1]
assert target==name and sighash.isdigit(), signature
date='-'.join(parts[-5:-2])
branch_ref='levin-release-20260812' # no '_' : FindFileHelper splits firmware names on '_'
stem='_'.join(['rusefi',branch_ref,date,target,sighash,source_commit[:8]])
shutil.copy2(fw/'deliver/rusefi.bin',out/(stem+'.bin'))
shutil.copy2(fw/'build/rusefi.srec',out/(stem+'_update.srec'))
blt=sorted((fw/'bootloader/blbuild').glob('openblt_*.bin'),key=lambda f:f.stat().st_mtime)[-1]
(out/'bin'/'device').mkdir(parents=True)
shutil.copy2(blt,out/'bin'/'device'/('_'.join(['openblt',branch_ref,date,target,sighash,source_commit[:8]])+'.bin'))
for f in sorted((root/'java_console/bin').iterdir()):
    (shutil.copytree if f.is_dir() else shutil.copy2)(f,out/'bin'/f.name)
shutil.copy2(ini,out/ini.name)
shutil.copy2(fw/'config/boards'/board/'README.md',out/'README.md')
for f in ('rusefi_updater.exe','rusefi_updater.sh','readme.html'):
    shutil.copy2(root/'misc/console_launcher'/f,out/f)
console=out/'console'; console.mkdir()
jar=root/'console/rusefi_console.jar'
assert jar.exists(), 'console jar missing: run ./gradlew :ui:shadowJar'
# Levin-specific console properties (custom boards replace shared_io.properties the same way):
# only Levin targets, no rusEFI-server autoupdate/simulator for this unofficial board.
overrides={'board_compatibility':f"{board},{board}_native",'autoupdate_bundle':'false','show_simulator':'false','firmware_rollback_enabled':'false'}
with zipfile.ZipFile(jar) as zin, zipfile.ZipFile(console/'rusefi_console.jar','w') as zout:
    for item in zin.infolist():
        data=zin.read(item.filename)
        if item.filename=='shared_io.properties':
            lines=[]
            for line in data.decode('latin-1').splitlines():
                key=line.split('=',1)[0].strip()
                lines.append(key+'='+overrides.pop(key) if key in overrides and '=' in line else line)
            lines+=[k+'='+v for k,v in overrides.items()]
            data=('\n'.join(lines)+'\n').encode('latin-1')
        zout.writestr(item,data)
with zipfile.ZipFile(console/'rusefi_console.jar') as z:
    props=z.read('shared_io.properties').decode('latin-1')
    assert f"board_compatibility={board},{board}_native" in props and 'autoupdate_bundle=false' in props
(console/'release.txt').write_text((root/'release.txt').read_text().rstrip('\n')+'\nplatform='+target+'\nrelease='+branch_ref+'\n',encoding='ascii')
for tool in ('STM32_Programmer_CLI','openocd'):
    shutil.copytree(root/'misc/install'/tool,console/tool)
mp=(fw/'build/rusefi.map').read_text(encoding='utf-8',errors='replace')
def sym(n):return int(re.search(r'0x([0-9a-f]+)\s+'+n+r'\s*=',mp)[1],16)
info={'base_tag':'release_20260812','base_commit':base,'source_commit':source_commit,'source_dirty':bool(subprocess.check_output(['git','diff','HEAD','--','firmware/config/boards/levin','firmware/controllers/trigger/decoders','firmware/controllers/algo/engine_types.h','firmware/integration/rusefi_config.txt','tools/levin','java_console'],cwd=root)),'mode':mode,'signature':signature,'bundle_target':target,'full_image':stem+'.bin','update_image':stem+'_update.srec','application_bytes':len(app),'main_heap_before_runtime_bytes':sym('__heap_end__')-sym('__heap_base__'),'ccm_heap_before_runtime_bytes':sym('__heap_ccm_end__')-sym('__heap_ccm_base__'),'full_image_address':'0x08000000','hardware_tested':False,'validation':['Application CRC','Full image/HEX/SREC consistency','Vectors','Exact INI signature','Runtime UART presence/absence','INI pins and visibility','Release base ancestry','Console bundle layout and Levin console properties']}
(out/'manifest.json').write_text(json.dumps(info,indent=2)+'\n',encoding='utf-8')
files=sorted(f for f in out.rglob('*') if f.is_file())
(out/'SHA256SUMS.txt').write_text(''.join(hashlib.sha256(f.read_bytes()).hexdigest()+'  '+f.relative_to(out).as_posix()+'\n' for f in files),encoding='ascii')
archive=out.with_suffix('.zip')
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
    for f in sorted(f for f in out.rglob('*') if f.is_file()):
        z.write(f,(Path(out.name)/f.relative_to(out)).as_posix())
with zipfile.ZipFile(archive) as z:assert z.testzip() is None
print('Package (console bundle):',archive)
