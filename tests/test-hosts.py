"""Exercise the exact hosts transaction with isolated files and stub macOS jobs."""
import os,hashlib,subprocess,tempfile
from pathlib import Path
if not __debug__ or os.getuid()==0:raise SystemExit('Use an unprivileged account with assertions enabled')
root=Path(__file__).resolve().parents[1]
def sha(blob):return hashlib.sha256(blob).hexdigest()
with tempfile.TemporaryDirectory(dir='/private/tmp',prefix='NetSwitch-hosts-') as tmp:
    d=Path(tmp)
    code=(root/'backend/hosts.zsh').read_text()
    for old,new in [
        ('/private/etc/',tmp+'/'),('/private/var/run/',tmp+'/'),
        ('EUID == 0',f'EUID == {os.getuid()}'),('$(stat -f %u /dev/console)','501'),
        (')" == 0',f')" == {os.getuid()}'),("/usr/bin/sudo -n -u '#501' ",''),
        ('/bin/launchctl','mock_launch'),('/usr/bin/killall','mock_hup'),('/usr/bin/dscacheutil','mock_flush')]:
        assert old in code,old
        code=code.replace(old,new)
    assert not any(k in code for k in ['/private/etc/','/private/var/run/','sudo ','killall','dscacheutil','launchctl'])
    code='d='+tmp+r'''
mock_launch() { print -r -- "$*" >> "$d/log"; [[ "$1" != kickstart || ! -e "$d/busy" ]]; }
mock_hup() { print -r -- "$*" >> "$d/log"; [[ ! -e "$d/fail" ]]; }
mock_flush() { print -r -- "$*" >> "$d/log"; }
'''+code
    hosts=d/'hosts'
    backup=d/'hosts.netswitch.bak'
    draft=d/"draft's file"
    log=d/'log'
    old=b'127.0.0.1 localhost\n::1 localhost\n'
    new=old+b'10.0.0.1 work.test alias  # $(touch /tmp/never-run-this)\n'
    hosts.write_bytes(old)
    hosts.chmod(0o644)
    draft.write_bytes(new)
    def run(*args,ok=True):
        r=subprocess.run(['/bin/zsh','-fc',code,'hosts',*args],capture_output=True,text=True,timeout=8)
        assert (r.returncode==0)==ok,(r.returncode,r.stderr,r.stdout)
        return r.stdout.strip()
    run('save',sha(new),sha(new),str(draft),ok=False)
    run('save',sha(old),sha(old),str(draft),ok=False)
    backup.symlink_to(hosts)
    run('save',sha(old),sha(new),str(draft),ok=False)
    backup.unlink()
    assert hosts.read_bytes()==old and not log.exists()
    assert run('save',sha(old),sha(new),str(draft))=='ok requested'
    assert backup.read_bytes()==old and hosts.read_bytes()==new and hosts.stat().st_mode&0o777==0o644
    assert log.read_text().splitlines()==['-flushcache','-HUP mDNSResponder','print system/local.netswitch.routes','kickstart system/local.netswitch.routes']
    stamp=d/'local.netswitch.routes.dns-generation'
    previous=stamp.read_text()
    assert run('flush')=='ok requested' and previous!=stamp.read_text()
    (d/'fail').touch()
    (d/'busy').touch()
    assert run('flush')=='failed pending'
    assert hosts.read_bytes()==new and backup.read_bytes()==old
    (d/'fail').unlink()
    draft.write_bytes(old)
    assert run('save',sha(new),sha(old),str(draft))=='ok pending'
    assert hosts.read_bytes()==old and backup.read_bytes()==new
    assert not list(d.glob('.netswitch-hosts.*'))
    print('PASS hosts atomic save, permissions, backup, stale data/symlink rejection, independent flush, cache generation, partial failures')
