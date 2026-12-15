"""Exercise the actual saving transaction using only temporary files and fake jobs."""
import os,json
import subprocess
import hashlib
import base64
import tempfile
import shutil
import plistlib
from pathlib import Path

if not __debug__ or os.getuid() == 0:
    raise SystemExit('请在普通用户下启用 Python 断言后运行模拟测试。')
root=Path(__file__).resolve().parents[1]
w=root/'.build'/'generated'
def sha(data): return hashlib.sha256(data).hexdigest()
src=b'fixture: v2'
dst=(w/'config-network').read_bytes()
initial=(w/'rules-initial.txt').read_bytes()
if 'NETSWITCH_OUTPUT_ROOT' not in os.environ:
    sites=[line.split()[1] for line in initial.splitlines() if line.startswith(b'site ')]
    assert sites==b'cdn-release.modao.cc cdn-sucai.modao.cc cdn-yunyin.modao.cc cdn.modao.cc images.modao.cc modao.cc ps.modao.cc'.split()
changed=initial.replace(b'30 300',b'60 120').replace(b'site cdn-release.modao.cc',b'site office.example.com')
fake_jobs=r"""
model_launchctl() {
  local job=${2##*/} v
  case "$1" in
    print-disabled) return 0 ;;
    print)
      [[ -f "$mock/$job.active" ]] || return 1
      read -r v < "$mock/$job.active"
      print -r -- "run interval = $v seconds" ;;
    bootout)
      print -r -- "stop $job" >> "$mock/log"
      /bin/unlink "$mock/$job.active" ;;
    bootstrap)
      job=${${3:t}%.plist}
      print -r -- "start $job" >> "$mock/log"
      if [[ -f "$mock/fail-$job" ]]; then
        /bin/unlink "$mock/fail-$job"
        return 1
      fi
      /usr/bin/plutil -extract StartInterval raw -o - "$3" > "$mock/$job.active" ;;
    *) return 1 ;;
  esac
}
"""
with tempfile.TemporaryDirectory(dir='/private/tmp',prefix='NetSwitch-test-') as td:
    d=Path(td).resolve()
    helper=d/'network'
    helper.write_bytes(src)
    rules=d/'settings'
    previous=d/'settings.previous'
    names=['local.netswitch.routes','local.netswitch.mount']
    files=[d/(n+'.plist') for n in names]
    active=[d/(n+'.active') for n in names]
    for p in files: shutil.copyfile(root/'launchd'/p.name,p)
    for p,seconds in zip(active,(10,20)): p.write_text(str(seconds)+'\n')
    save=(w/'save-built.zsh').read_text().replace('62ecf9361d5124f5a40471c42d0c4b0af6a328076e54bc55f850ff9856f32ad0',sha(src))
    replacements={
        '/Library/PrivilegedHelperTools/local.netswitch-network':str(helper),
        '/private/var/db/local.netswitch.rules':str(rules),
        '/private/var/db/local.netswitch.tmp':str(d/'tmp'),
        '/private/var/run/local.netswitch.routes.switch-lock':str(d/'switch-lock'),
        '/Library/LaunchDaemons/'+files[0].name:str(files[0]),
        '/Users/sampleuser/Library/LaunchAgents/'+files[1].name:str(files[1]),
        '(( EUID == 0 ))':f'(( EUID == {os.getuid()} ))',
        ')" == 0 ]]':f')" == {os.getuid()} ]]',
        '$(stat -f %u /dev/console)':'501',
        'owners=(0 501)':f'owners=({os.getuid()} {os.getuid()})',
        "/usr/bin/sudo -n -u '#501' ":'',
        'launchctl ':'model_launchctl ',
    }
    for find,rep in replacements.items():
        assert find in save,find
        save=save.replace(find,rep)
    for forbidden in ['/private/var/', '/Library/', 'sudo ', ' launchctl ']:assert forbidden not in save
    save='mock='+str(d)+'\n'+fake_jobs+save
    def persist(old,settings,new,good,intervals=(10,20,10,20)):
        r=subprocess.run(['/bin/zsh','-fc',save,'test',sha(old),sha(settings),
                          base64.b64encode(new),sha(new),*map(str,intervals)],capture_output=True,timeout=10)
        assert (r.returncode==0)==good,(r.returncode,r.stdout,r.stderr,intervals)
        if good: assert r.stdout.strip()==b'saved',r
        else: assert b'saved' not in r.stdout
    def verify(values,loaded=(True,True)):
        for path,job,n,enabled in zip(files,active,values,loaded):
            data=plistlib.loads(path.read_bytes())
            assert data.pop('StartInterval')==n
            template=plistlib.loads((root/'launchd'/path.name).read_bytes())
            template.pop('StartInterval')
            assert data==template
            assert job.exists()==enabled
            if enabled: assert int(job.read_text())==n
    for bad in ('',0,4,3601,'15.5',' 15','5x','05','-1','1+9','15;echo'):
        persist(src,initial,initial,False,(10,20,bad,20))
        verify((10,20))
    persist(src,initial,initial,True,(10,20,5,20))
    verify((5,20))
    assert not rules.exists() and helper.read_bytes()==src
    assert previous.read_bytes()==b'checks 10 20\n'+initial
    assert (d/'log').read_text().splitlines()==['stop '+names[0],'start '+names[0]]
    persist(src,initial,initial,False,(10,20,15,20))
    verify((5,20))
    active[1].unlink()
    persist(src,initial,initial,True,(5,20,5,3600))
    verify((5,3600),(True,False))
    assert len((d/'log').read_text().splitlines())==2
    active[1].write_text('3600\n')
    snapshot=previous.read_bytes()
    (d/('fail-'+names[1])).touch()
    persist(src,initial,changed,False,(5,3600,17,34))
    verify((5,3600))
    assert previous.read_bytes()==snapshot and not rules.exists() and helper.read_bytes()==src
    persist(src,initial,changed,True,(5,3600,17,34))
    verify((17,34))
    assert previous.read_bytes()==b'checks 5 3600\n'+initial
    assert rules.read_bytes()==changed and helper.read_bytes()==dst and (d/'settings.bak').read_bytes()==initial
    persist(dst,changed,changed,True,(17,34,10,20))
    verify((10,20))
    assert previous.read_bytes()==b'checks 17 34\n'+changed
    print('PASS timer-only, on/off, bounds, stale values, rollback, combined save, backup and restore')
    persist(src,initial,changed,False)
    persist(dst,initial,initial,False)
    for data in [changed+b'site www.google.com\n',changed+b'site bad;word.test\n',changed+b'default office.example.com\n',changed.replace(b'default google.com\n',b''),changed.replace(b'60 120',b'9 2')]:
        persist(dst,changed,data,False)
        assert rules.read_bytes()==changed
    persist(dst,changed,initial,True)
    assert (d/'settings.bak').read_bytes()==changed and rules.read_bytes()==initial
    print('PASS config migration, backup, edit, restore, stale edits, invalid inputs')
    from group_fixture import group,grouped
    extra=group('a'*32,'设计协作',['office.example.com'])
    v2=(grouped(initial.decode(),['studio'])+extra+group('b'*32,'空组',enabled=False)).encode()
    # Simulate an already installed v3 reader without depending on a local build artifact.
    legacy=b'fixture: previous reader'
    save=save.replace('legacy=44e2e67a20654276682b82858dddf7a317a5a61f3f8fe9806bd0ae0e64d09be0','legacy='+sha(legacy))
    helper.write_bytes(legacy)
    persist(legacy,initial,initial,True)
    assert helper.read_bytes()==legacy
    persist(legacy,initial,v2,True)
    assert rules.read_bytes()==v2 and helper.read_bytes()==dst and previous.read_bytes()==b'checks 10 20\n'+initial
    for bad in [v2+extra.encode(),v2.replace(b'group site',b'group ai'),v2.replace(b' wifi 1 ',b' vpn 1 '),
                v2.replace(b'host google.com\n',b''),v2+b'host google.com\n',v2.replace(b' wifi 1 ',b' wifi 3 '),
                v2+b'host invalid_domain\n',v2+b'host tool.example.com\n'*256]:
        persist(dst,v2,bad,False)
        assert rules.read_bytes()==v2
    persist(dst,v2,initial,True)
    assert previous.read_bytes()==b'checks 10 20\n'+v2
    persist(dst,initial,v2,True)
    assert rules.read_bytes()==v2
    prev=b'fixture: version 4.2'
    save=save.replace('prior_reader=153f54f5fe2e54c3a555f18970e4473081668c9932b313c60d08b42286747984','prior_reader='+sha(prev))
    helper.write_bytes(prev)
    templates=json.loads((root/'resources/messaging.json').read_text())
    messaging=v2+b''.join(group(p['id'],p['name'],p['hosts'],icon=p['icon']).encode() for p in templates)
    persist(prev,v2,messaging,True)
    assert helper.read_bytes()==dst and rules.read_bytes()==messaging and previous.read_bytes()==b'checks 10 20\n'+v2
    persist(dst,messaging,v2,True)
    assert rules.read_bytes()==v2
    print('PASS 4.2 reader migration, messaging groups, original settings recovery')
    print('PASS v3 migration, custom/empty groups, disabled state, invalid IDs, Google protection, group backup and restore')

    # Simulate the installed 4.3 reader and verify both the new and legacy snapshots.
    old43=b'fixture: installed 4.3'
    save=save.replace('messaging_reader=ecf2913e38cbf14e34f4755fdad0bfc459f0342eecdb116529c0a815582ae814','messaging_reader='+sha(old43))
    helper.write_bytes(old43)
    scope=b' '+b'c'*64+b':5a625YeM'
    scoped=v2.replace(b'v2 ',b'v3 ',1).replace(b'\n',scope+b'\n',2).replace(scope+b'\n',b'\n',1)
    for invalid in (scoped.replace(scope,b' office'),scoped.replace(scope,scope+b',office'),scoped.replace(scope,scope+b','),
                    scoped.replace(scope,b' *'),scoped.replace(b'v3 ',b'v2 ',1),
                    scoped.replace(scope,b' home:YWJj'),scoped.replace(scope,b' office,$(echo)')):
        persist(old43,v2,invalid,False)
        assert helper.read_bytes()==old43 and rules.read_bytes()==v2
    persist(old43,v2,scoped,True)
    assert helper.read_bytes()==dst and rules.read_bytes()==scoped
    assert previous.read_bytes()==b'checks 10 20\n'+v2
    persist(dst,scoped,v2,True)
    assert previous.read_bytes()==b'checks 10 20\n'+scoped
    print('PASS 4.3 reader upgrade, Wi-Fi scope validation and backup restoration')

    v3=b''.join(x+(b' any' if x.startswith(b'group ') and b' wifi ' in x else b'')+b'\n' for x in v2.replace(b'v2 ',b'v3 ',1).splitlines())
    v4=v3.replace(b'v3 30 300\n',b'v4 30 300 cn\n')
    assert v4!=v3
    persist(dst,v2,v3,True)
    persist(dst,v3,v4.replace(b' cn\n',b' all\n'),False)
    persist(dst,v3,v4,True)
    assert rules.read_bytes()==v4 and previous.read_bytes()==b'checks 10 20\n'+v3
    persist(dst,v4,v3,True)
    assert rules.read_bytes()==v3 and previous.read_bytes()==b'checks 10 20\n'+v4
    print('PASS extra CN policy explicit save, invalid mode rejection and rollback to default')

    dns=v3.replace(b'v3 30 300\n',b'v5 30 300 dns\n')
    both=dns.replace(b' dns\n', b' cn-dns\n')
    for invalid in [b'cn',b'all',b'dns cn',b'dns;id',b'']:
        persist(dst,v3,dns.replace(b' dns\n',b' '+invalid+b'\n'),False)
    persist(dst,v3,dns.replace(b' any\n',b'\n',1),False)
    persist(dst,v3,dns,True)
    persist(dst,dns,both,True)
    persist(dst,both,v3,True)
    print('PASS v5 scoped DNS flags, invalid modes and downgrade')
    service=b'net-11111111-1111-1111-1111-111111111111'
    for flag in (b'standard',b'cn',b'dns',b'cn-dns'):
        routed=v3.replace(b'v3 30 300\n',b'v6 30 300 '+flag+b'\n')
        routed=routed.replace(b'group site wifi ',b'group site '+service+b' ',1).replace(b' any\n',b'\nip 10.30.0.0/16\n',1)
        persist(dst,v3,routed,True)
        assert rules.read_bytes()==routed
        persist(dst,routed,v3,True)
        assert previous.read_bytes()==b'checks 10 20\n'+routed
    for invalid in (b'net-en5',service+b';id',b'default',b'net-../etc',service+b'X'):
        persist(dst,v3,routed.replace(service,invalid),False)
    persist(dst,v3,routed.replace(b'group default default ',b'group default '+service+b' '),False)
    persist(dst,v3,routed.replace(b'\nip 10.30',b' any\nip 10.30'),False)
    print('PASS service UUID validation, built-in group upgrades, v6 DNS flags and backups')
    compact=v3+b'host *.weixin.qq.com mp,news.eu\n'
    persist(dst,v3,compact,True)
    for invalid in [b'*.qq mp',b'*.*.qq.com mp',b'*.qq.com',b'*.qq.com .mp',b'*.qq.com mp,,news',
                    b'*.qq.com mp,mp',b'*.qq.com mp;id',b'*.qq.com $(id)',b'*.qq.com google',b'*.qq.com '+b'x'*64,
                    b'*.qq.com '+b','.join(str(i).encode() for i in range(513))]:
        persist(dst,compact,v3+b'host '+invalid+b'\n',False)
        assert rules.read_bytes()==compact
    persist(dst,compact,v3,True)
    assert previous.read_bytes()==b'checks 10 20\n'+compact
    print('PASS wildcard save and restore, malformed members, protection, injection and expansion bounds')
    ips=b'ip 192.168.0.0/16\nip 172.16.0.0/12\nip 10.0.0.0/8\nip 10.1.2.2/31\nip 203.0.113.8\n'
    for raw in (v3,v4,dns,both):
        next_rules=raw.replace(b' any\n',b' any\n'+ips,1)+b'ip 192.168.50.21\n'
        persist(dst,v3,next_rules,True)
        persist(dst,next_rules,v3,True)
        assert previous.read_bytes()==b'checks 10 20\n'+next_rules
    for invalid in (b'192.168.*.*',b'127.0.0.1',b'192.168.0.0/15',b'10.1.0.1/16',b'8.0.0.0/8',
                    b'172.32.0.0/16',b'172.16.0.0/11',b'10.0.0.1 tail',b'10.0.0.1\nip 10.0.0.1',
                    b'10.0.0.0/08',b'10.0.0.0/8/9',b'10.000.3.4',b'10.0.0.0/$(id)',b'10.0.0.0/0',
                    b'198.18.0.3',b'100.127.0.1',b'169.254.3.2',b'224.0.0.1',b'10.0.256.1',b'::1'):
        persist(dst,v3,v3+b'ip '+invalid+b'\n',False)
    persist(dst,v3,v3+b''.join(f'ip 10.0.{i//256}.{i%256}\n'.encode() for i in range(512)),False)
    persist(dst,v3,v3+b'host 10.1.2.3\n',False)
    print('PASS numeric IPv4 rows, formats, rollback, injection and private CIDR boundaries')
