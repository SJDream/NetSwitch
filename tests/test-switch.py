"""Run the real switch transaction against disposable jobs, mount and routes."""
import os, subprocess, tempfile, hashlib
from pathlib import Path

if not __debug__ or os.getuid()==0:
    raise SystemExit('请使用普通用户和 Python 断言运行测试。')
root=Path(__file__).resolve().parents[1]
generated=root/'.build/generated'
baseline=b'fixture: v2'
new=(generated/'config-network').read_bytes()
fake=r'''
scutil() { cat >/dev/null; }
launchctl() {
  local label job
  case $1 in
    print-disabled)
      for label in local.netswitch.routes local.netswitch.mount; do
        [[ ! -e "$d/$label.disabled" ]] || print -r -- "\"$label\" => disabled"
      done
      return 0 ;;
    print) [[ -e "$d/${2##*/}" ]] ;;
    disable) : > "$d/${2##*/}.disabled" ;;
    enable) [[ ! -e "$d/${2##*/}.disabled" ]] || /bin/unlink "$d/${2##*/}.disabled" ;;
    bootout) /bin/unlink "$d/${2##*/}" ;;
    bootstrap)
      job=${${3:t}%.plist}
      if [[ -e "$d/fail-$job" ]]; then /bin/unlink "$d/fail-$job"; return 1; fi
      : > "$d/$job" ;;
    *) return 1 ;;
  esac
}
mount() { [[ ! -f "$d/mounted" ]] || print '//fixture@192.168.50.20/workfiles on /Volumes/workfiles (smbfs)' ; }
netstat() {
  local gw
  for f in "$d"/ip-*(N); do gw=192.168.8.1; [[ ! -s "$f" ]] || read -r gw < "$f"; print "${${f:t}#ip-} $gw UHS en0"; done
  [[ ! -e "$d/lan" ]] || print '192.168/16 192.168.8.1 UGSc en0'
  print -l '10.33 192.168.8.1 UGSc en0' '172.16/12 192.168.8.1 UGScI en0' '10.44/16 192.168.8.1 UGSc en21'
}
route() {
  case $2 in
    get)
      if [[ "$3" == default ]]; then print 'interface: en21'
      elif [[ -f "$d/ip-$3" ]]; then print 'gateway: 192.168.8.1\ninterface: en0'
      else print 'destination: default\ninterface: en21'; fi ;;
    delete)
      if [[ "$3" == -net ]]; then
        print -r -- "$*" >> "$d/net-log"
        [[ "$4" == 192.168.0.0/16 ]] && /bin/unlink "$d/lan"
      else /bin/unlink "$d/ip-$4"; fi ;;
    add) : > "$d/ip-$4" ;;
    *) return 1 ;;
  esac
}
'''
with tempfile.TemporaryDirectory(dir='/private/tmp',prefix='NetSwitch-jobs-') as tmp:
    d=Path(tmp).resolve()
    daemon='local.netswitch.routes'
    agent='local.netswitch.mount'
    for name in [daemon,agent]:
        (d/name).touch()
        (d/(name+'.plist')).touch()
    (d/'mount-helper').touch()
    helper=d/'helper'
    helper.write_bytes(baseline)
    state=d/'owned'
    server=d/'ip-192.168.50.20'
    public=d/'ip-203.0.113.21'
    unrelated=d/'ip-203.0.113.22'
    marker=d/'share-only'
    for item in [server,public,unrelated,d/'mounted']:item.touch()
    state.write_text('203.0.113.21 1 192.168.8.1\n203.0.113.22 1\n')
    code=(generated/'switch-built.zsh').read_text().replace('62ecf9361d5124f5a40471c42d0c4b0af6a328076e54bc55f850ff9856f32ad0',hashlib.sha256(baseline).hexdigest())
    for old,replacement in {
        '/Library/LaunchDaemons/':str(d)+'/',
        '/Users/sampleuser/Library/LaunchAgents/':str(d)+'/',
        '/Library/PrivilegedHelperTools/local.netswitch-network':str(helper),
        '/Users/sampleuser/Library/Application Support/NetSwitchSupport/netswitch-mount':str(d/'mount-helper'),
        '/private/var/run/local.netswitch.routes':str(state),
        '/private/var/db/local.netswitch.':str(d)+'/',
        '(( EUID == 0 ))':f'(( EUID == {os.getuid()} ))',
        '$(stat -f %u /dev/console)':'501',
        # Do not rewrite an embedded helper digest that starts with a zero.
        ')" == 0 ]]':f')" == {os.getuid()} ]]',
    }.items():
        assert old in code,old
        code=code.replace(old,replacement)
    assert '/Library/' not in code and '/private/var/' not in code
    assert hashlib.sha256(new).hexdigest() in code
    code=code.replace('loaded() {','d='+str(d)+'\n'+fake+'\nloaded() {',1)
    def run(action,ok=True):
        r=subprocess.run(['/bin/zsh','-fc',code,'test',action],capture_output=True,timeout=10,text=True)
        assert (r.returncode==0)==ok,(action,r.returncode,r.stdout,r.stderr)
        return ' '.join(r.stdout.split())
    def check(expected):
        actual=run('status')
        assert actual==expected+' en21',(actual,expected)
        assert unrelated.exists()
    check('on on yes yes')
    for action in ['mount-off','mount-on','share-route','share-check','share-eject','release-route']:
        run(action,False)
    assert helper.read_bytes()==baseline and public.exists() and server.exists()
    (d/('fail-'+daemon)).touch()
    run('routes-off',False)
    check('on on yes yes')
    assert helper.read_bytes()==baseline and not marker.exists() and not (d/'rules').exists()
    run('routes-off')
    check('off on yes yes')
    assert marker.exists() and (d/daemon).exists() and not public.exists()
    assert helper.read_bytes()==new and (d/'rules').read_bytes()==(generated/'rules-initial.txt').read_bytes()
    run('routes-on')
    check('on on yes yes')
    assert not marker.exists()
    (d/agent).unlink()
    (d/(agent+'.disabled')).touch()
    run('routes-off')
    check('off off yes yes')
    assert not marker.exists() and not (d/daemon).exists()
    run('routes-on')
    check('on off yes yes')
    (d/'shares').touch()
    run('routes-off')
    check('off off yes yes')
    assert server.exists() and marker.exists() and (d/daemon).exists()
    run('routes-on')
    print('PASS independent jobs, reader migration, rollback, no legacy controls or implicit SMB routes')

    public.write_text('192.168.8.1\n')
    state.write_text('203.0.113.21 1 192.168.8.1\n203.0.113.22 1 10.0.0.1\n')
    run('routes-off')
    assert not public.exists() and unrelated.exists() and state.read_text()==''
    print('PASS manual off removes only matching owned routes through other gateways')
    run('routes-on')
    (d/'lan').touch()
    state.write_text('192.168.0.0/16 1 192.168.8.1\n10.33.0.0/16 1 10.0.0.1\n'
                     '172.16.0.0/12 1 192.168.8.1\n10.44.0.0/16 1 192.168.8.1\n')
    run('routes-off')
    assert not (d/'lan').exists() and state.read_text()==''
    assert (d/'net-log').read_text()=='-n delete -net 192.168.0.0/16 192.168.8.1 -ifp en0\n'
    print('PASS manual off withdraws only matching owned LAN prefixes')
