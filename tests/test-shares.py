"""Exercise the actual share installer, daemon and login agent using local fakes."""
import re
from pathlib import Path
import subprocess,hashlib,base64,os,tempfile,shutil,fcntl
if not __debug__ or os.getuid()==0: raise SystemExit('Use an unprivileged account with assertions')
root=Path(__file__).resolve().parents[1]
w=root/'.build/generated'
def sha(b): return hashlib.sha256(b).hexdigest()
def run(code,*args,ok=True):
    r=subprocess.run(['/bin/zsh','-fc',code,'probe',*args],text=True,capture_output=True,timeout=12)
    assert (r.returncode==0)==ok,(r.returncode,r.stderr[-500:],r.stdout[-500:])
    return r.stdout.strip()
with tempfile.TemporaryDirectory(dir='/private/tmp',prefix='NetSwitch-bind-') as tmp:
    d=Path(tmp)
    helper=d/'local.netswitch-network'
    mount=d/'netswitch-mount'
    agent='local.netswitch.mount'
    daemon='local.netswitch.routes'
    for name in [agent,daemon]:
        shutil.copyfile(root/'launchd'/(name+'.plist'),d/(name+'.plist'))
    (d/daemon).touch()
    (d/(agent+'.disabled')).touch()
    prof=d/'local.netswitch.shares'
    (d/'local.netswitch.rules').write_text('fixture')
    helper.write_bytes((w/'config-network').read_bytes())
    mount.write_bytes(b'fixture: 4.6 mount')
    original=mount.read_bytes()
    def sandbox(src):
        src=src.replace('/Users/sampleuser/Projects/NetSwitch/网络分流开关.app/Contents/MacOS/NetworkSwitch',str(d/'stub'))
        for old in ['/Library/LaunchDaemons/','/Users/sampleuser/Library/LaunchAgents/','/Users/sampleuser/Library/Application Support/NetSwitchSupport/','/Library/PrivilegedHelperTools/','/private/var/db/','/private/var/run/']:
            src=src.replace(old,str(d)+'/')
        src=src.replace("owners=(0 501)",f'owners=({os.getuid()} {os.getuid()})').replace('$(stat -f %u /dev/console)','501').replace('EUID == 0',f'EUID == {os.getuid()}').replace('EUID == 501',f'EUID == {os.getuid()}').replace("/usr/bin/sudo -n -u '#501' ",'').replace('launchctl ','fake_job ')
        src=re.sub(r'\)" == (?:0|501)\b', ')" == '+str(os.getuid()), src)
        assert not any(v in src for v in ['launchctl ','/Library/','/private/var/','sudo '])
        return 'd='+str(d)+'\n'+src
    fake=r"""
fake_job() {
  local name=${2##*/} label
  case "$1" in
    print-disabled)
      for label in local.netswitch.routes local.netswitch.mount; do
        [[ ! -f "$d/$label.disabled" ]] || print -r -- "\"$label\" => disabled"
      done;return 0 ;;
    print)
      [[ -f "$d/$name" ]] || return 1
      print -r -- "run interval = $(/usr/bin/plutil -extract StartInterval raw -o - "$d/$name.plist") seconds" ;;
    disable) : > "$d/$name.disabled" ;;
    enable) [[ ! -e "$d/$name.disabled" ]] || /bin/unlink "$d/$name.disabled" ;;
    bootout) /bin/unlink "$d/$name" ;;
    bootstrap)
      name=${${3:t}%.plist}
      if [[ -f "$d/fail-$name" ]]; then /bin/unlink "$d/fail-$name";return 1;fi
      : > "$d/$name" ;;
    *) return 1 ;;
  esac
}
"""
    script=fake+sandbox((w/'save-shares-built.zsh').read_text().replace('36c42294cfd3dcc4ae9f05521e4f54f26c1dc819c08aeeb42708a3083c2930ad',sha(original)))
    key='1'*64
    wire='2'*64
    wifi='4'*64+' en0 Y29tcGFueQ== 0 20 192.168.50.20 workfiles\n'
    other=f'{key} en0 SG9tZQ== 1 15 192.168.8.20 files\n'
    lan=f'{wire} en17 TGFi 1 30 10.22.8.20 work\n'
    data=('shares1\n'+wifi+other+lan).encode()
    def persist(old,new,enabled='off',before='20',after='15',ok=True):
        return run(script,sha(old) if old else 'absent',base64.b64encode(new).decode(),sha(new),enabled,'10',before,'10',after,ok=ok)
    for bad in [data+other.encode(),data.replace(b'192.168.8.20',b'1.2.3.4'),data.replace(b'files',b'../etc'),data.replace(b'4'*64,b'any'),data.replace(b'4'*64,b'office'),data.replace(b'15 ',b'01 '),data.replace(b'en17',b'en1;')]:
        persist(None,bad,ok=False)
        assert not prof.exists()
    (d/('fail-'+agent)).touch()
    persist(None,data,ok=False)
    assert not prof.exists() and mount.read_bytes()==original and (d/daemon).exists() and not (d/agent).exists()
    assert persist(None,data)=='saved'
    assert (d/agent).exists() and prof.read_bytes()==data and mount.read_bytes()==(w/'mount-network').read_bytes()
    persist(None,data,'on','15','15',False)
    before=prof.stat().st_ino
    assert persist(data,data,'on','15','15')=='saved'
    assert prof.stat().st_ino==before and not (d/'local.netswitch.shares.bak').exists()
    assert (d/agent).exists() and (d/daemon).exists()
    print('PASS first migration, invalid SMB data, job restore on failure, stale edits')
    routes=sandbox((w/'config-network').read_text().split('case "$1" in\n  routes)')[0])
    mocks=r"""
share_identity() {
  if [[ "$1" == en0 ]]; then print -r -- "$current 192.168.8.1"
  elif [[ "$1" == en17 && "$wired" == yes ]]; then print -r -- "$wire 10.22.8.1"
  else return 1; fi
}
netstat() { [[ ! -f "$state.smb" ]] || awk '{print $1,$2,"UHS",$3}' "$state.smb"; }
route() { print -r -- "$*" >> "$d/actions"; }
share_path() { [[ "$ready" == yes ]]; }
"""
    def route_step(current,wired):
        run(routes+mocks+'\ncurrent=$1 wired=$2 wire=$3;sync_shares',current,wired,wire)
        return set((d/'local.netswitch.routes.smb').read_text().splitlines())
    assert route_step(key,'yes')=={'192.168.8.20 192.168.8.1 en0','10.22.8.20 10.22.8.1 en17'}
    assert route_step('3'*64,'yes')=={'10.22.8.20 10.22.8.1 en17'}
    assert route_step('3'*64,'no')==set()
    assert 'delete -host 10.22.8.20 10.22.8.1 -ifp en17' in (d/'actions').read_text()
    print('PASS Wi-Fi + Ethernet independent paths, wrong network and withdrawal')
    user=sandbox(mount.read_text().rsplit('\nrun_shares\n',1)[0]).replace('/usr/bin/nc ','fake_nc ')
    assert '/usr/bin/open ' not in user and '/usr/bin/nc ' not in user
    user=user.replace('$EPOCHSECONDS','$clock')
    user+=mocks+"""
mount_client() {
  if [[ "$1" == --share-session ]]; then [[ "$awake" == yes ]]; return; fi
  print -r -- "$1 $3/$4"
  return "$outcome"
}
fake_nc() { return 0; }
getconf() { print -r -- "$d/"; }
sysctl() { print boot; }
volume_path() { [[ "$mounted" == yes ]] && print /Volumes/files; }
current=$1 wired=$2 wire=$3 ready=$4 clock=$5 outcome=$6 awake=$7 mounted=$8
run_shares
"""
    def tick(t,network=key,wired='no',ready='yes',outcome=0,awake='yes',mounted='no'):
        return run(user,network,wired,wire,ready,str(t),str(outcome),awake,mounted)
    marker=d/f'local.netswitch.boot.{key}.192.168.8.20.files'
    request='--mount-silent 192.168.8.20/files'
    for wake in range(45):
        assert not tick(1000+wake*900,awake='no') and not marker.exists()
    assert not tick(50000,wired='yes') and not tick(50010,wired='yes')
    assert tick(50030,wired='yes').splitlines()==[request,'--mount-silent 10.22.8.20/work']
    assert not tick(50700)
    assert not tick(50730,network='3'*64) and not marker.exists()
    assert not tick(50800) and not tick(50820,ready='no')
    with (d/'local.netswitch.boot.192.168.8.20.files.lock').open('a') as lock:
        fcntl.lockf(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        assert not tick(50840)
    assert tick(50860,outcome=2)==request
    assert not tick(51860) and ' auth ' in marker.read_text()
    assert not tick(51900,network='3'*64) and not tick(51930)
    assert tick(51960,outcome=3)==request
    assert not tick(53000) and ' cancelled ' in marker.read_text()
    assert not tick(53030,network='3'*64) and not tick(53060)
    assert tick(53090,outcome=1)==request and not tick(53670)
    assert tick(53690,outcome=1)==request and tick(54290,outcome=1)==request
    assert not tick(55000) and ' paused ' in marker.read_text()
    assert not tick(55100,mounted='yes') and ' mounted ' in marker.read_text()
    print('PASS 45 dark wakes, settling, concurrent lock, login, cancellation and retry budget')
    assert persist(data,('shares1\n'+wifi).encode(),'on','15','15')=='saved'
    assert not (d/agent).exists() and (d/daemon).exists() and (d/'local.netswitch.shares.bak').read_bytes()==data
    print('PASS per-network auto/manual binding, login cooldown, route guard and disabling last automatic share')

    # Validate the two actual names using the generated matcher, not a substitute.
    def ssid(s):return sha(('netswitch.ssid.v1:'+s).encode())
    known=['Demo-Office','DEMO-LAB']
    def row(s):
        return f'{ssid(s)} en0 {base64.b64encode(s.encode()).decode()} 0 20 192.168.50.20 workfiles\n'
    next_data=('shares1\n'+''.join(row(s) for s in sorted(known,key=ssid))).encode()
    assert persist(prof.read_bytes(),next_data,'off','15','15')=='saved'
    assert prof.read_bytes()==next_data and not (d/agent).exists()
    exact=routes+'''
ipconfig() { if [[ "$1" == getifaddr ]]; then echo 192.168.5.30; else echo 192.168.5.1;fi; }
known_wifi_key() { [[ -n "$named" ]] && print -r -- "$named"; }
wifi_identity() { print -r -- "unidentified 192.168.5.1"; }
netstat() { [[ ! -f "$state.smb" ]] || awk '{print $1,$2,"UHS",$3}' "$state.smb"; }
route() { print -r -- "$*" >> "$d/actions"; }
share_path() { return 1; }
named=$1
sync_shares
'''
    for s in ['Demo-Office','DEMO-LAB','DEMO-TEST','demo-office','']:
        run(exact,ssid(s) if s else '')
        assert (d/'local.netswitch.routes.smb').read_text().strip()==('192.168.50.20 192.168.5.1 en0' if s in known else '')
    print('PASS only Demo-Office / DEMO-LAB, reject unknown, similarly named and unavailable SSID')
    # Standalone command and GUI share the same saved binding and route checks.
    probe=sandbox((w/'share-probe.zsh').read_text()).replace('/usr/bin/open ','fake_open ')
    assert '/usr/bin/open ' not in probe
    probe=probe.replace('# Called without elevation.',r'''
ipconfig() { if [[ "$1" == getifaddr ]]; then echo 192.168.60.34; else echo 192.168.60.2; fi; }
known_wifi_key() { print -r -- "$named"; }
wifi_identity() { return 1; }
share_path() { [[ "$ready" == yes ]]; }
volume_path() { :; }
fake_open() { print -r -- "opened $1"; }
mount_client() { print -r -- "$1 $3/$4"; }
getconf() { print -r -- "$d/"; }
sysctl() { print boot; }
named=$2 ready=$3
# Called without elevation.''')
    assert 'en0' in run(probe,'check-legacy-share',ssid('DEMO-LAB'),'yes')
    assert run(probe,'open-legacy-share',ssid('Demo-Office'),'yes')=='--mount-manual 192.168.50.20/workfiles'
    for name,ready in [('DEMO-TEST','yes'),('Demo-Office','no'),('','yes')]:
        assert 'opened' not in run(probe,'open-legacy-share',ssid(name) if name else '',ready,ok=False)
    prof.unlink()
    assert 'opened' not in run(probe,'open-legacy-share',ssid('Demo-Office'),'yes',ok=False)
    print('PASS manual shortcut honors current bindings, refuses wrong SSID on the former gateway')
