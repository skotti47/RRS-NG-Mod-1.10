import pathlib as P, subprocess as S, re, shutil, hashlib, json
p=P.Path(__file__).parent; stock=P.Path(r'E:\RRS_Dev\RRS_1.10'); objdump=P.Path(r'E:\RRS_Dev\msys64\ucrt64\bin\objdump.exe'); out=p/'payload'/'rrs-ng-mod'; b=out/'bin'; b.mkdir(parents=True,exist_ok=False)
external={x.name.lower():x for x in (stock/'bin').glob('*.dll')}; internal={x.name.lower():x for x in (p/'lib').glob('*.dll')}; dep={**external,**internal}; system=P.Path(r'C:\Windows\System32'); files={}; missing=set(); manifests={}
def sha(f): return hashlib.sha256(f.read_bytes()).hexdigest()
def add(src,dest):
 if dest.exists(): assert sha(src)==sha(dest); return
 dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dest);files[str(dest.relative_to(out)).replace('\\','/')]=sha(dest)
 proc=S.run([str(objdump),'-p',str(src)],capture_output=True,text=True,encoding='utf-8',errors='replace',check=True)
 for i in re.findall(r'DLL Name:\s*([^\s]+)',proc.stdout):
  k=i.lower()
  if k in dep:add(dep[k],b/dep[k].name)
  elif k.startswith(('api-ms-win-','ext-ms-win-')) or (system/i).is_file() or k in ('vulkan-1.dll',):pass
  else: missing.add(i)
add(p/'bin'/'viewer.exe',b/'viewer.exe')
for folder in ('platforms','imageformats','tls','styles','generic','networkinformation'):
 for f in (stock/'bin'/folder).glob('*.dll'):
  # qpdf requires QtPdf but used only file preview; not needed by Viewer.
  if f.name.lower()=='qpdf.dll':continue
  add(f,b/'plugins'/folder/f.name)
assert not missing,missing
(b/'qt.conf').write_text('[Paths]\nPlugins=plugins\n',encoding='utf-8')
# Preserve matching RRS GPL and common dependency notices, but describe actual target correctly.
for f in ('LICENSE','LICENSE-Russian'): shutil.copy2(p/'source'/f,out/f)
common=P.Path(r'E:\RRS_Dev\rrs_ng_mod_20261226\v194\build-input\payload\rrs-ng-mod')
shutil.copytree(common/'environment',out/'environment')
shutil.copytree(common/'licenses',out/'licenses')
notes=out/'licenses'/'THIRD_PARTY_NOTICES.txt'; text=notes.read_text(encoding='utf-8-sig');text=text.replace('modified Viewer and launcher','modified viewer mod, not an independent launcher').replace('RRS v1.9.4 (b8d5a5572d3437b8786360c3d32dc7f236a42033)','RRS v1.10.0-devel (55ecf7e13fc501c1c2902682599a0550205d3c80)');text=text.split('Offline launcher illustrations')[0];notes.write_text(text,encoding='utf-8')
files={str(x.relative_to(out)).replace('\\','/'):sha(x) for x in out.rglob('*') if x.is_file()}
(p/'payload-sha256.json').write_text(json.dumps(files,indent=2),encoding='utf-8')
print('Payload',len(files),'files',sum(x.stat().st_size for x in out.rglob('*') if x.is_file()),'bytes; viewer',files['bin/viewer.exe'])
print('Runtime internal:',sorted(x.name for x in b.glob('*.dll') if x.name.lower() in internal))
