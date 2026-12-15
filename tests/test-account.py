"""Exercise the shipped runtime templates under a second, simulated macOS login."""
import base64
import hashlib
import os
from pathlib import Path
import plistlib
import re
import subprocess
import tempfile

if os.getuid() == 0 or not __debug__:
    raise SystemExit('Run as an ordinary user with assertions enabled')
if os.environ.get('NETSWITCH_LEGACY_PROFILE') == '1':
    raise SystemExit(0)  # Explicit legacy-profile build, tested by the original suites.
root = Path(__file__).resolve().parents[1]
def digest(data):
    return hashlib.sha256(data).hexdigest()

with tempfile.TemporaryDirectory(dir='/private/tmp') as tmp:
    d = Path(tmp)
    subprocess.run([root/'.build/check-account', d], check=True)
    data = {p.name: p.read_bytes() for p in d.iterdir()}
    for name, raw in data.items():
        if not name.endswith('.plist') and name != 'rules':
            subprocess.run(['/bin/zsh','-fn',d/name],check=True)
        assert b'@UID@' not in raw and b'@WIFI@' not in raw and b'@HOME@' not in raw
        assert not re.search(rb'(?<![\w])501(?![\w])|\ben0\b|192\.168\.50\.20|/Projects/NetSwitch',raw), name
    assert b'console_active' in data['route'] and b'en7' in data['route']
    assert b'[[ "$inactive" == no ]] && plan_routes' in data['route']
    assert b'u725/u725' not in data['agent'] and b'u725/reader' in data['agent']
    assert data['rules'].count(b' any\n') == 3 and b'Demo-Office' not in data['rules']
    prefix='local.netswitch.u725'
    for kind,period in [('routes',10),('mount',20)]:
        name=kind+'.plist'
        plist=plistlib.loads(data[name])
        assert plist['Label']==prefix+'.'+kind
        normalized=subprocess.check_output(['/usr/bin/plutil','-replace','StartInterval','-integer',str(period),'-o','-',d/name])
        assert normalized==data[name] and digest(normalized).encode() in data['save']
    for k in ('route','agent','routes.plist','mount.plist','rules'):
        assert base64.b64encode(data[k]) in data['setup']
        assert digest(data[k]).encode() in data['setup']
    print('PASS account isolation, interface binding, scoped defaults, generated script and plist integrity')
    fake=r'''
scutil() { cat >/dev/null; }
launchctl() {
  case $1 in
    print) [[ -f "$mock/${2##*/}.active" ]] || return 1
      print "run interval = 10 seconds";;
    print-disabled)
      local f
      for f in "$mock"/*.disabled(N); do print -r -- "\"${f:t:r}\" => disabled"; done
      return 0;;
    bootstrap) : > "$mock/${${3:t}%.plist}.active";;
    bootout) /bin/unlink "$mock/${2##*/}.active";;
    disable) : > "$mock/${2##*/}.disabled";;
    enable) [[ ! -f "$mock/${2##*/}.disabled" ]] || /bin/unlink "$mock/${2##*/}.disabled";;
    *) return 1;;
  esac
}
chmod() { if [[ "$1" == +a ]]; then return 0; fi; /bin/chmod "$@"; }
'''
    uid=str(os.getuid())
    def sandbox(code):
        code=code.replace('EUID == 0', 'EUID == '+uid).replace('$(stat -f %u /dev/console)','725')
        code=code.replace('$(id -nu "$uid")','fixture').replace('/usr/bin/sudo -n -H -u "#$uid" -- ', '')
        code=code.replace('$(stat -f %u "$dir")" == 0','$(stat -f %u "$dir")" == '+uid)
        for path in ['/private/var/db','/private/var/run','/Library/LaunchDaemons','/Library/PrivilegedHelperTools','/Users/sampleuser']:
            code=code.replace(path,str(d/'fake'/Path(path).name))
        code=code.replace("/usr/bin/sudo -n -u '#725' ", '').replace('owners=(0 725)', f'owners=({uid} {uid})')
        code=re.sub(r'\)" == (?:0|725)\b', ')" == '+uid, code)
        code=code.replace('"725" == '+uid, '"725" == 725')
        assert '/usr/bin/sudo' not in code and '/private/var/' not in code and '/dev/console' not in code
        return 'mock='+tmp+'\n'+fake+code
    for path in ('db','run','sampleuser','LaunchDaemons','PrivilegedHelperTools'):
        (d/'fake'/path).mkdir(parents=True)
    def run(script,success=False,args=()):
        result=subprocess.run(['/bin/zsh','-fc',script,'test',*args],text=True,capture_output=True,timeout=15)
        assert (result.returncode==0)==success,(result.returncode,result.stderr[-480:],result.stdout[-150:])
        return result
    setup=sandbox(data['setup'].decode())
    db=d/'fake/db'/prefix
    assert 'console' in run(setup.replace('uid=725\n','uid=726\n')).stderr
    assert 'payload' in run(setup.replace(digest(data['agent']),'0'*64)).stderr
    assert not db.exists()
    failure=run(setup.replace('install_root "$work/system"', 'fail injected\ninstall_root "$work/system"'))
    assert 'injected' in failure.stderr, failure.stderr[-480:]
    assert not db.exists() and not list(d.glob('*.disabled')) and not list((d/'fake').rglob('netswitch-mount'))
    assert run(setup,True).stdout.strip()=='installed'
    assert (db/'config.rules').read_bytes()==data['rules'] and (db/'config.shares').read_bytes()==b'shares1\n'
    assert (db/'config.device').read_text()=='en7\n' and len(list(d.glob('*.disabled')))==2
    assert 'exists' in run(setup).stderr
    assert (db/'config.rules').read_bytes()==data['rules']
    print('PASS simulated setup, console mismatch, corrupt payload, rollback, disabled jobs and repeat install')
    # Exercise the actual post-install scripts on the installed, isolated files.
    control=sandbox(data['switch'].decode())
    for action in ('routes-on','routes-off'):
        run(control,True,[action])
        assert (d/(prefix+'.routes.active')).exists()==(action=='routes-on')
    original=data['rules']
    updated=original.replace(b'v3 30 300',b'v3 60 300')
    settings=sandbox(data['save'].decode())
    args=[digest(data['route']),digest(original),base64.b64encode(updated),digest(updated),'10','20','10','20']
    helper=next((d/'fake/PrivilegedHelperTools').glob('*-network'))
    assert len({data['route51'],data['route52'],data['route53'],data['route54'],data['route55'],data['route']})==6
    for name in ('save','switch','shares'):
        assert digest(data['route52']).encode() in data[name],name
        assert digest(data['route55']).encode() in data[name],name
        assert digest(data['route54']).encode() in data[name],name
        assert digest(data['route53']).encode() in data[name],name
    assert data['route51']!=data['route'] and digest(data['route51']).encode() in data['save']
    helper.write_bytes(data['route51']+b'unknown')
    run(settings,False,[digest(helper.read_bytes()),*args[1:]])
    helper.write_bytes(data['route51'])
    run(settings,True,[digest(data['route51']),*args[1:]])
    assert helper.read_bytes()==data['route']
    assert (db/'config.rules.bak').read_bytes()==original
    helper.write_bytes(data['route52'])
    dns=updated.replace(b'v3 60 300',b'v5 60 300 dns')
    run(settings,True,[digest(data['route52']),digest(updated),base64.b64encode(dns),digest(dns),*args[4:]])
    assert helper.read_bytes()==data['route'] and (db/'config.rules').read_bytes()==dns
    helper.write_bytes(data['route53'])
    lan=dns.replace(b' any\n',b' any\nip 192.168.0.0/16\n',1)
    run(settings,True,[digest(data['route53']),digest(dns),base64.b64encode(lan),digest(lan),*args[4:]])
    assert helper.read_bytes()==data['route'] and (db/'config.rules').read_bytes()==lan
    assert (db/'config.rules.bak').read_bytes()==dns
    helper.write_bytes(data['route54'])
    run(settings,True,[digest(data['route54']),digest(lan),base64.b64encode(updated),digest(updated),*args[4:]])
    assert helper.read_bytes()==data['route']
    helper.write_bytes(data['route55'])
    snapshots=[db/name for name in ['config.rules','config.rules.bak','config.rules.previous']]
    before=[file.read_bytes() for file in snapshots]
    patch=[digest(data['route55']),digest(updated),base64.b64encode(updated),digest(updated),*args[4:]]
    run(settings,False,[patch[0],digest(lan),*patch[2:]])
    assert helper.read_bytes()==data['route55']
    run(settings,True,patch)
    assert helper.read_bytes()==data['route'] and before==[file.read_bytes() for file in snapshots]
    run(settings,False,patch)
    print('PASS helper-only DNS update verifies revisions and preserves both restore points')
    helper.write_bytes(data['route55'])
    run(settings,True,[digest(data['route55']),digest(updated),base64.b64encode(lan),digest(lan),*args[4:]])
    assert helper.read_bytes()==data['route'] and (db/'config.rules').read_bytes()==lan
    run(settings,True,[digest(data['route']),digest(lan),base64.b64encode(updated),digest(updated),*args[4:]])
    print('PASS account-specific 5.1 through 5.5 route upgrades and rejection of unknown revisions')
    assert (db/'config.rules').read_bytes()==updated
    run(settings,False,args)
    assert (db/'config.rules.bak').read_bytes()==lan
    shares=sandbox(data['shares'].decode())
    # Only a known previous agent may be replaced by the in-place update.
    agent=next((d/'fake').rglob('netswitch-mount'))
    assert digest(data['previous']).encode() in data['shares']
    upgrade=[digest(b'shares1\n'),base64.b64encode(b'shares1\n'),digest(b'shares1\n'),'off','10','20','10','20']
    agent.write_bytes(data['previous']+b'unexpected')
    run(shares,False,upgrade)
    agent.write_bytes(data['previous'])
    run(shares,True,upgrade)
    assert agent.read_bytes()==data['agent'] and (db/'config.shares').read_bytes()==b'shares1\n'
    assert not (d/(prefix+'.routes.active')).exists() and not (db/'config.share-only').exists()
    print('PASS 5.0 agent upgrade, unknown revision rejected, settings preserved')
    binding=b'shares1\n'+b'a'*64+b' en7 SG9tZQ== 0 20 192.168.8.20 files\n'
    run(shares,True,[digest(b'shares1\n'),base64.b64encode(binding),digest(binding),'off','10','20','10','20'])
    assert (db/'config.shares').read_bytes()==binding and (db/'config.rules').read_bytes()==updated
    assert (db/'config.share-only').exists() and (d/(prefix+'.routes.active')).exists()
    print('PASS post-install route toggle, rule save, stale-write guard and manual share binding')
