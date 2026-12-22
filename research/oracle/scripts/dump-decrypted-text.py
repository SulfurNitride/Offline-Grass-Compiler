#!/usr/bin/env python3
# Launch SkyrimSE.exe 1.6.1170 (no SKSE) in the private sweep prefix, read the
# SteamStub-decrypted .text from process memory, and write a decrypted PE copy
# for offline disassembly. Output must stay under captures/private/.
# Usage: research/oracle/scripts/dump-decrypted-text.py captures/private/<run>
# Needs the overlay from run-engine-reference-sweep.sh. With yama ptrace_scope=1
# the reader must be the game's ancestor, which is why this script launches it.
import os,sys,time,subprocess,re,struct,signal
proj=os.path.abspath(os.path.join(os.path.dirname(__file__),"..","..",".."))
ov=f"{proj}/runtime/private/sweep-game"; pfx=f"{proj}/runtime/private/compatdata-sweep"
steam=os.path.expanduser("~/.local/share/Steam"); proton=f"{steam}/compatibilitytools.d/GE-Proton10-34"
out=sys.argv[1]; os.makedirs(out,exist_ok=True)
env=dict(os.environ,STEAM_COMPAT_DATA_PATH=pfx,STEAM_COMPAT_CLIENT_INSTALL_PATH=steam,STEAM_COMPAT_APP_ID="489830",SteamAppId="489830",SteamGameId="489830",WINEDEBUG="-all")
TEXT_RVA,TEXT_SIZE=0x1000,0x174d938
probe=bytes.fromhex("48895C24085748 83EC20F30F1022".replace(" ",""))  # captured 0x1A0240 prologue
log=open(f"{out}/proton.log","w")
p=subprocess.Popen([f"{proton}/proton","run","./SkyrimSE.exe"],cwd=ov,env=env,stdout=log,stderr=log)
def kill():
    subprocess.run([f"{proton}/files/bin/wineserver","-k"],env=dict(env,WINEPREFIX=f"{pfx}/pfx"))
try:
    t0=time.time()
    while time.time()-t0<240:
        time.sleep(3)
        pids=[d for d in os.listdir("/proc") if d.isdigit()]
        for pid in pids:
            try: cmd=open(f"/proc/{pid}/cmdline","rb").read()
            except Exception: continue
            if b"SkyrimSE.exe" not in cmd or b"proton" in cmd: continue
            try: maps=open(f"/proc/{pid}/maps").read()
            except Exception: continue
            bases=[int(l.split("-")[0],16) for l in maps.splitlines() if l.endswith("SkyrimSE.exe")]
            if not bases: continue
            base=min(bases)
            try:
                with open(f"/proc/{pid}/mem","rb") as m:
                    m.seek(base+0x1A0240); head=m.read(len(probe))
                    if head!=probe: print(f"{time.time()-t0:.0f}s pid {pid} base {base:#x}: not decrypted yet ({head[:6].hex()})",flush=True); continue
                    m.seek(base+TEXT_RVA); text=m.read(TEXT_SIZE)
            except PermissionError as e: print("permission:",e); sys.exit(2)
            open(f"{out}/SkyrimSE.text.bin","wb").write(text)
            pe=bytearray(open(f"{ov}/SkyrimSE.exe","rb").read()); pe[0x400:0x400+TEXT_SIZE]=text
            open(f"{out}/SkyrimSE.decrypted.exe","wb").write(pe)
            print(f"dumped .text from pid {pid} base {base:#x} after {time.time()-t0:.0f}s",flush=True); sys.exit(0)
    print("timeout"); sys.exit(1)
finally:
    kill()
