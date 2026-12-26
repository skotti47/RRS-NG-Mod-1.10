from pathlib import Path
import asyncio, time, struct, os, sys, shutil, socket, subprocess, ctypes as C, ctypes.wintypes as W, collections, json, hashlib
r=Path(__file__).parent; v=r.parent; f=r/'fixture'
# Only isolated fixture, never user installation. Fresh source and DLL are paired.
pb=r/'install-build'/'payload'/'rrs-ng-mod'/'bin'
for src,dst in [(v/'bin'/'viewer.exe',pb/'viewer.exe'),(v/'lib'/'network.dll',pb/'network.dll'),(v/'lib'/'io-controller.dll',pb/'io-controller.dll')]:
    shutil.copy2(src,dst)
stocksha='874B4102277BE35C8A01510E1902A1F65BBBB6F461B37AE98B07705619CDE0A6'
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest().upper()
assert sha(f/'bin'/'simulator.exe')=='B292DA1D2BF6A06B4D3DAB1B5FCF8B46969EBF5590982A62CE826781E6EC465A'
if (f/'bin'/'viewer.exe').exists() and sha(f/'bin'/'viewer.exe')==stocksha:
    (f/'rrs-ng-mod'/'backup').mkdir(parents=True,exist_ok=True)
    shutil.copy2(f/'bin'/'viewer.exe',f/'rrs-ng-mod'/'backup'/'viewer.exe')
    shutil.copy2(r/'install-build'/'RRSNGViewerProxy.exe',f/'bin'/'viewer.exe')
assert sha(f/'rrs-ng-mod'/'backup'/'viewer.exe')==stocksha
shutil.copytree(r/'install-build'/'payload',f,dirs_exist_ok=True)
shutil.copytree(r/'install-build'/'stock-turnouts',f/'routes',dirs_exist_ok=True)
assert '<listen_host>127.0.0.1</listen_host>' in (f/'cfg'/'tcp-server.xml').read_text(encoding='utf-8-sig')
assert '<port>22472</port>' in (f/'cfg'/'tcp-server.xml').read_text(encoding='utf-8-sig')
for port in (22472,22473):
    with socket.socket() as sock: sock.bind(('127.0.0.1',port))
    print("loopback port available",port,flush=True)
# Private desktop; no switching user desktop.
H=W.HANDLE; P=C.c_void_p
U=C.WinDLL('user32',use_last_error=True);K=C.WinDLL('kernel32',use_last_error=True)
def sig(d,n,rest,types):
    fn=getattr(d,n);fn.restype=rest;fn.argtypes=types;return fn
class SI(C.Structure):
    _fields_=[('cb',W.DWORD),('lpReserved',W.LPWSTR),('lpDesktop',W.LPWSTR),('lpTitle',W.LPWSTR),('dwX',W.DWORD),('dwY',W.DWORD),('dwXSize',W.DWORD),('dwYSize',W.DWORD),('dwXCountChars',W.DWORD),('dwYCountChars',W.DWORD),('dwFillAttribute',W.DWORD),('dwFlags',W.DWORD),('wShowWindow',W.WORD),('cbReserved2',W.WORD),('lpReserved2',P),('hStdInput',H),('hStdOutput',H),('hStdError',H)]
class PI(C.Structure):
    _fields_=[('hProcess',H),('hThread',H),('dwProcessId',W.DWORD),('dwThreadId',W.DWORD)]
create=sig(U,'CreateDesktopW',H,[W.LPCWSTR,W.LPCWSTR,P,W.DWORD,W.DWORD,P])
close=sig(U,'CloseDesktop',W.BOOL,[H])
start=sig(K,'CreateProcessW',W.BOOL,[W.LPCWSTR,W.LPWSTR,P,P,W.BOOL,W.DWORD,P,W.LPCWSTR,C.POINTER(SI),C.POINTER(PI)])
wait=sig(K,'WaitForSingleObject',W.DWORD,[H,W.DWORD])
code=sig(K,'GetExitCodeProcess',W.BOOL,[H,C.POINTER(W.DWORD)])
term=sig(K,'TerminateProcess',W.BOOL,[H,W.UINT]);ch=sig(K,'CloseHandle',W.BOOL,[H])
name='RRS_NG_Reconnect110_'+str(os.getpid())
desktop=create(name,None,None,0,0x1ff,None)
assert desktop,C.get_last_error()
def launch(exe,args):
    exe=Path(exe);i=SI();i.cb=C.sizeof(i);i.lpDesktop='WinSta0\\'+name;pi=PI()
    cmd=C.create_unicode_buffer(subprocess.list2cmdline([str(exe),*map(str,args)]))
    if not start(str(exe),cmd,None,None,False,0,None,str(exe.parent),C.byref(i),C.byref(pi)):raise OSError(C.get_last_error())
    print('private process',pi.dwProcessId,exe.name,flush=True);return pi
getText=sig(U,'GetWindowTextW',C.c_int,[H,W.LPWSTR,C.c_int])
cbtype=C.WINFUNCTYPE(W.BOOL,H,W.LPARAM)
enum=sig(U,'EnumDesktopWindows',W.BOOL,[H,cbtype,W.LPARAM])
post=sig(U,'PostMessageW',W.BOOL,[H,W.UINT,W.WPARAM,W.LPARAM])
def windows():
    result=[]
    @cbtype
    def cb(hwnd,lparam):
        buf=C.create_unicode_buffer(512);getText(hwnd,buf,512)
        if buf.value:result.append((hwnd,buf.value))
        return 1
    enum(desktop,cb,0)
    return result
def sendkey(vk,down):
    wins=[w for w in windows() if 'Russian Railway Simulator' in w[1]]
    assert wins,windows()
    print('private key',vk,down,wins,flush=True)
    for h,_ in wins:post(h,0x100 if down else 0x101,vk,1 if down else -1073741823)
def readlog():
    try:return (f/'logs'/'viewer.log').read_text('utf-8',errors='replace')
    except OSError:return ''
def active(pi):
    return wait(pi.hProcess,0)==258
async def until(func,desc,timeout=60):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        if func():return
        if viewer and not active(viewer): raise RuntimeError('viewer ended: '+readlog()[-2000:])
        await asyncio.sleep(.25)
    raise RuntimeError('timeout '+desc+'\n'+readlog()[-4000:])
sessions=[]; clienttasks=set(); pend_cut=set(); malformed=set(); alter=set()
async def frame(reader):
    pre=await reader.readexactly(4);n=struct.unpack('>I',pre)[0]
    assert 10<=n<=128*1024*1024,n
    return pre+await reader.readexactly(n-4)
async def bridge(clientreader,clientwriter):
    idx=len(sessions)+1
    rec={'idx':idx,'sent':collections.Counter(),'received':collections.Counter(),'break':None,'commands':[]}
    sessions.append(rec);print('new session',idx,flush=True)
    backendwriter=None
    async def up():
        while True:
            d=await frame(clientreader);kind=d[4];rec['sent'][kind]+=1
            if kind in (10,11,12,13,14,15,28,29,30,31,42):rec['commands'].append(kind)
            backendwriter.write(d);await backendwriter.drain()
    async def down():
        while True:
            d=await frame(backendreader);kind=d[4];rec['received'][kind]+=1
            if idx in alter and kind==17:
                # A valid complete frame for a different route (same serialized length).
                assert d[5]==0
                d=bytearray(d);d[-1]^=1
                rec['break']='changed route';clientwriter.write(d);await clientwriter.drain()
                alter.discard(idx);continue
            if idx in pend_cut and kind==25:
                part=d[:max(6,len(d)//2)]
                rec['break']=f'mid-frame {len(part)}/{len(d)}'
                clientwriter.write(part);await clientwriter.drain();await asyncio.sleep(.20)
                pend_cut.discard(idx);return
            if idx in malformed and kind==25:
                rec['break']='invalid size zero';clientwriter.write(b'\0\0\0\0')
                await clientwriter.drain();malformed.discard(idx)
                await asyncio.sleep(.25);return
            clientwriter.write(d);await clientwriter.drain()
    try:
        backendreader,backendwriter=await asyncio.open_connection('127.0.0.1',22472)
        a,b=asyncio.create_task(up()),asyncio.create_task(down())
        done,pending=await asyncio.wait((a,b),return_when=asyncio.FIRST_COMPLETED)
        for t in pending:t.cancel()
        await asyncio.gather(a,b,return_exceptions=True)
    finally:
        clientwriter.close()
        if backendwriter:backendwriter.close()
        # preserve details of socket's actual packet sequence
        print('closed session',idx,rec['break'],dict(rec['sent']),dict(rec['received']),flush=True)
def accept(a,b):
    t=asyncio.create_task(bridge(a,b));clienttasks.add(t);t.add_done_callback(clienttasks.discard)
viewer=None;sv=None
async def main():
    global viewer,sv
    out=(r/'simulator.stdout.log').open('wb')
    sv=subprocess.Popen([str(f/'bin'/'simulator.exe'),'--route=experimental-polygon_v2.0','--scenario=startup'],cwd=f/'bin',stdout=out,stderr=subprocess.STDOUT,creationflags=subprocess.CREATE_NO_WINDOW)
    try:
        for i in range(120):
            try:
                # avoid a TCP connection probe: stock 1.10 parser has shared buffer.
                import subprocess as SP
                output=SP.check_output(['netstat','-ano','-p','tcp'],creationflags=SP.CREATE_NO_WINDOW).decode(errors='replace')
                if any('127.0.0.1:22472' in l and 'LISTENING' in l and l.split()[-1]==str(sv.pid) for l in output.splitlines()):break
            except Exception:pass
            if sv.poll() is not None: raise RuntimeError('stock simulator exited')
            await asyncio.sleep(.25)
        else:raise RuntimeError('loopback stock server not listening')
        relay=await asyncio.start_server(accept,'127.0.0.1',22473)
        async with relay:
            print("stock simulator listening loopback",sv.pid,flush=True)
            viewer=launch(f/'bin'/'viewer.exe',['--host-address','127.0.0.1','--port','22473'])
            await until(lambda:'NG local session season locked' in readlog() and 'Got info about 51 vehicles' in readlog() and 'NG turnout snapshot:' in readlog() and len(sessions)==1,'first full route',90)
            await asyncio.sleep(4)
            assert sessions[0]['received'][25]>=5 and sessions[0]['received'][26]>=5
            print('INITIAL PASS',flush=True)
            # Drop with a real position frame only partially delivered; leave key held on old connection
            sendkey(0x20,True);await asyncio.sleep(1)
            pend_cut.add(1)
            await until(lambda:readlog().count('observer restored; explicit control required')>=1 and len(sessions)>=2,'first reconnect ready',45)
            # No implicit claim or command on resumed socket; release old held input (must not replay)
            sendkey(0x20,False);await asyncio.sleep(2)
            assert sessions[1]['commands']==[],sessions[1]
            assert all(sessions[1]['sent'][x]>=1 for x in (2,37,5,4,3,6,7,8,9,32)),sessions[1]
            assert sessions[1]['received'][25]>=3 and sessions[1]['received'][26]>=1
            print('RECONNECT1 PASS no implicit command',flush=True)
            # Explicit new selection via normal viewer input; server confirms; no fake control acceptance.
            sendkey(0x0D,True);sendkey(0x0D,False)
            await until(lambda:'explicit control selection confirmed by server' in readlog(),'explicit control authority',12)
            assert sessions[1]['commands'].count(15)==1,sessions[1]
            print('EXPLICIT CONTROL PASS',flush=True)
            sendkey(0x20,True);await asyncio.sleep(.8);sendkey(0x20,False)
            await until(lambda:sessions[1]['commands'].count(30)>=2,'fresh actual horn input',6)
            print('FRESH CAB INPUT PASS',flush=True)
            pend_cut.add(2)
            await until(lambda:readlog().count('observer restored; explicit control required')>=2 and len(sessions)>=3,'second reconnect ready',45)
            await asyncio.sleep(1);assert sessions[2]['commands']==[],sessions[2]
            print('RECONNECT2 PASS',flush=True)
            malformed.add(3)
            await until(lambda:readlog().count('observer restored; explicit control required')>=3 and len(sessions)>=4,'invalid frame recovery',45)
            await asyncio.sleep(1);assert sessions[3]['commands']==[],sessions[3]
            print('INVALID FRAME RECOVERY PASS',flush=True)
            alter.add(5);pend_cut.add(4)
            await until(lambda:'NG reconnect rejected:' in readlog() and len(sessions)==5,'different route refusal',45)
            await asyncio.sleep(3)
            assert len(sessions)==5 and sessions[4]['commands']==[]
            assert 'Route changed; restart Viewer.' in readlog()
            assert readlog().count('Got info about 51 vehicles')==1
            assert readlog().count('NG reconnect: fresh simulation clock verified')==3
            print('DIFFERENT ROUTE REFUSAL PASS; no rebuild',flush=True)
    finally:
        if viewer:
            for h,title in windows():
                if 'Russian Railway Simulator' in title:post(h,0x10,0,0)
            for _ in range(20):
                if not active(viewer):break
                await asyncio.sleep(.25)
            if active(viewer):term(viewer.hProcess,99);wait(viewer.hProcess,5000)
            ch(viewer.hThread);ch(viewer.hProcess)
        for t in tuple(clienttasks):t.cancel()
        if clienttasks:await asyncio.gather(*clienttasks,return_exceptions=True)
        if sv and sv.poll() is None: sv.terminate();sv.wait(timeout=10)
        out.close()
        (r/'reconnect-wire.json').write_text(json.dumps(sessions,indent=2),encoding='utf8')
        for n in ('viewer.log','viewer-crash.log','journal.log'):
            if (f/'logs'/n).exists():shutil.copy2(f/'logs'/n,r/('test-'+n))
try:
    asyncio.run(main())
finally:
    close(desktop)

