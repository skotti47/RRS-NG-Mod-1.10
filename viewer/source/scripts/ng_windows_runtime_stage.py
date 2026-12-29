from pathlib import Path
import subprocess,shutil,re,json,os,collections,hashlib
import argparse
parser=argparse.ArgumentParser(description="Stage NG Viewer MSVCRT runtime using matching Qt SDK, and audit DLL names")
for key in ("viewer","rrs-lib","prefix","mingw-bin","qt-sdk","stock-bin","stock-modules","output"):
 parser.add_argument("--"+key,required=True,type=Path)
a=parser.parse_args();B=a.output;BIN=B/'bin';assert not B.exists();BIN.mkdir(parents=True)
M=a.mingw_bin;QT=a.qt_sdk/'bin';obj=M/'objdump.exe';system=Path(os.environ['SystemRoot'])/'System32';known={p.name.lower() for p in system.glob('*.dll')};stock=a.stock_bin;pre=a.prefix/'bin';lib=a.rrs_lib
roots=[lib,pre,stock,M,QT];lists={r:{p.name.lower():p for p in r.glob('*.dll')} for r in roots};runtime={'libgcc_s_seh-1.dll','libstdc++-6.dll','libwinpthread-1.dll'}
def get(name):
 n=name.lower()
 if n in runtime:return lists[M][n]
 if n.startswith('qt6') and n in lists[QT]:return lists[QT][n]
 for r in (lib,pre,M,stock,QT):
  if n in lists[r]:return lists[r][n]
 return None

def imports(p):
 proc=subprocess.run([str(obj),'-p',str(p)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=40);assert proc.returncode==0,(str(p),proc.stderr);return re.findall(rb'DLL Name:\s*([^\r\n]+)',proc.stdout)
viewer=a.viewer;shutil.copy2(viewer,BIN/'viewer.exe');queue=[(viewer,'viewer')];report={};missing=[]
# Required Qt plugins. These are stock official Qt 6.8, not the earlier UCRT Qt.
for sub in ('platforms','imageformats','iconengines','networkinformation','styles','tls','generic'):
 if (QT.parent/'plugins'/sub).exists():
  (BIN/sub).mkdir()
  for p in (QT.parent/'plugins'/sub).glob('*.dll'):
   if p.name.endswith('d.dll'):continue
   shutil.copy2(p,BIN/sub/p.name);queue.append((p,'qt-plugin'))
# Ensure DLL imports of all original IO and display plugins can also be resolved in the same process.
for p in a.stock_modules.rglob('*.dll'):
 if 'iocontroller' in p.name.lower() or 'display' in p.name.lower():queue.append((p,'stock-plugin'))
seen=set();copied={};external=[]
while queue:
 p,role=queue.pop(0);key=str(p).lower()
 if key in seen:continue
 seen.add(key)
 for bs in imports(p):
  n=bs.decode().strip();lname=n.lower()
  if lname.startswith(('api-ms-win-','ext-ms-win-')) or (lname in known and get(n) is None):continue
  q=get(n)
  if not q:
   missing.append((str(p),n));continue
  if lname not in copied:
   shutil.copy2(q,BIN/q.name);copied[lname]={'source':q.name,'sha256':hashlib.sha256(q.read_bytes()).hexdigest()};queue.append((q,'dll'))
 print(role,p.name,flush=True)
assert not missing,missing
# Viewer and patched IO/controller/network/file system are all from exact MSVCRT build; Qt and plugins stay official.
assert 'ucrt64' not in json.dumps(copied).lower();assert 'msvcrt.dll' in [x.decode().strip().lower() for x in imports(viewer)]
(B/'REPORT.json').write_text(json.dumps({'dlls':copied,'modules_scanned':len(seen),'missing':missing,'viewer_sha256':hashlib.sha256(viewer.read_bytes()).hexdigest()},indent=2));print('RUNTIME',len(copied),'dlls',sum(p.stat().st_size for p in B.rglob('*') if p.is_file()),flush=True)
