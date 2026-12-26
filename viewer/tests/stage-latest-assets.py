import pathlib as P, subprocess as S, json, hashlib, shutil
p=P.Path(__file__).parent; src=p/'source'; f=p/'latest-fixture'; old='74cb51e921e48121ac5d822ba2f3107eb556d160'; new='55ecf7e13fc501c1c2902682599a0550205d3c80'
def git(*args):return S.check_output(['git','-C',str(src),*args]);
assert git('rev-parse','HEAD').decode().strip()==new
paths=git('diff','--name-only',old,new,'--','cfg','data/animations','data/models_ktx').decode().splitlines(); report=[]
for q in paths:
 # The local installed 1.10 uses KTX2-source models installed under data/models.
 dest=q.replace('data/models_ktx/','data/models/'); path=f/dest; assert f.resolve() in path.resolve().parents
 prev=S.run(['git','-C',str(src),'cat-file','blob',old+':'+q],capture_output=True)
 if prev.returncode==0:
  assert path.is_file(),path
  assert path.read_bytes()==prev.stdout,('fixture old asset mismatch',dest)
 else: assert not path.exists(),('new asset already exists',dest)
 content=git('cat-file','blob',new+':'+q);path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(content)
 assert path.read_bytes()==content
 report.append({'source':q,'target':dest,'sha256':hashlib.sha256(content).hexdigest()})
(p/'latest-assets.json').write_text(json.dumps(report,indent=2),encoding='utf-8');print('Applied exact upstream latest asset changes in isolated fixture:',len(report))
