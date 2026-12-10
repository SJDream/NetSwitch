from pathlib import Path
import os,tempfile,subprocess,json
if not __debug__ or os.getuid() == 0:
    raise SystemExit('请在普通用户下启用 Python 断言后运行模拟测试。')
root=Path(__file__).resolve().parents[1]
w=root/'.build'/'generated'
import hashlib
def ssid(name):return hashlib.sha256(('netswitch.ssid.v1:'+name).encode()).hexdigest()
for file in ['config-network','mount-network','switch-built.zsh','share-probe.zsh','save-shares-built.zsh','save-built.zsh']:
    for retired in ('company_wifi','192.168.60.2','02:00:00:00:00:01','== office','share-route)'):
        assert retired not in (w/file).read_text(),(file,retired)
probe=(root/'backend/wifi-identity.zsh').read_text()+"""
ipconfig() { if [[ "$1" == getifaddr ]]; then echo 192.168.60.12; else echo "$GW"; fi; }
scutil() { cat >/dev/null; echo "ProfileID : $PROFILE"; }
wifi_identity "$1"
"""
def identity(profile,gw='192.168.8.1',mode=''):
    return subprocess.run(['/bin/zsh','-fc',probe,'probe',mode],text=True,capture_output=True,
                          env={'PROFILE':profile,'GW':gw,'PATH':'/usr/bin:/bin:/usr/sbin:/sbin'}).stdout.strip()
assert identity('',mode='routing')=='unidentified 192.168.8.1'
assert not identity('') and not identity('<redacted>') and not identity('1'*64,'bad')
assert identity('1'*64).endswith(' 192.168.8.1')
assert identity('1'*64)!=identity('2'*64)
assert identity('1'*64)==identity('1'*64,mode='display')
assert identity('1'*64,'192.168.60.2',mode='display')==identity('1'*64,'192.168.60.2')
assert identity('','192.168.60.2',mode='routing')=='unidentified 192.168.60.2'
print('PASS no special gateway, hardware address or implicit office identity')
with tempfile.TemporaryDirectory(dir='/private/tmp',prefix='NetSwitch-test-') as td:
    d=Path(td).resolve()
    rules=d/'rules'
    s=(w/'config-network').read_text().split('case "$1" in\n  routes)')[0]
    s=s.replace('/private/var/db/local.netswitch.rules',str(rules)).replace('/private/var/run/local.netswitch.routes',str(d/'state')).replace(')" == 0 ]]',f')" == {os.getuid()} ]]').replace('(( EUID == 0 ))',f'(( EUID == {os.getuid()} ))')
    s=s.replace("/private/var/db/local.netswitch.shares",str(d/"bindings"))
    overrides=d/'hosts'
    overrides.write_text('# empty\n')
    s=s.replace('/private/etc/hosts',str(overrides))
    marker=d/"share-only"
    s=s.replace("/private/var/db/local.netswitch.share-only",str(marker))
    s=s.replace('/usr/sbin/lsof -nP -a -u 501 -i4 -FpnT','fake_all_peers')
    assert '/usr/sbin/lsof -nP -a -u 501' not in s
    s+=r"""
scutil() {
  if [[ "$1" == --dns ]]; then
    print -rl -- 'DNS configuration' 'resolver #1' '  nameserver[0] : 192.168.8.1' '  if_index : 8 (en0)' \
      'DNS configuration (for scoped queries)' 'resolver #1' '  nameserver[0] : 192.0.2.53' '  if_index : 9 (en21)' \
      'resolver #2' '  nameserver[0] : fe80::1%en0' '  nameserver[1] : 192.168.8.53' '  if_index : 8 (en0)'
    return
  fi
  local line key cmd owner rev names
  while read -r line; do
    cmd=${line%% *}; key=${line##* }
    case "$cmd" in
      list) [[ ! -f "$state.policy" ]] || print "subKey [0] = $dns_prefix-1/DNS" ;;
      show) print "<dictionary> {"; cat "$state.policy" ;;
      d.add)
        case "$line" in
          *NetSwitchOwner*) owner=$key ;;
          *NetSwitchRevision*) rev=$key ;;
          *SupplementalMatchDomains\ *) names=$line ;;
          *ServerAddresses*) [[ "$key" == 192.168.8.53 ]] || print 'Bad DNS' ;;
        esac ;;
      set)
        print -rl -- "NetSwitchOwner : $owner" "NetSwitchRevision : $rev" "$names" '}' > "$state.policy"
        print set >> "$state.writes" ;;
      remove) /bin/unlink "$state.policy"; print remove >> "$state.writes" ;;
    esac
  done
  return 0
}
wifi_answers() {
  local name
  for name in "$@"; do
    print -r -- "$name" >> "$state.questions"
    case "$name" in
      mp.weixin.qq.com) print "$name 203.0.113.63" ;;
      news.eu.weixin.qq.com) print "$name 203.0.113.94" ;;
      office.example.com) print "$name 203.0.113.22" ;;
      other.example.com) print "$name 203.0.113.19"; print "$name 203.0.113.95" ;;
    esac
  done
}
fake_all_peers() {
  print checked >> "$state.scan"
  print -l f1 'n10.0.0.1:5->203.0.113.88:443' TST=ESTABLISHED f2 'n1:1->203.0.113.94:443' f3 'n1:1->203.0.113.95:443' f4 'n1:1->10.0.0.32:80' f5 'n1:1->203.0.113.22:443' f6 'n1:1->203.0.113.91:443' TST=CLOSED
}
known_wifi_key() { [[ -n "$SSID_KEY" ]] && print -r -- "$SSID_KEY"; }
wifi_identity() {
  [[ "$MOCK_OFFLINE" != yes ]] || return 1
  if [[ -n "$MOCK_WIFI" ]]; then print -r -- "$MOCK_WIFI"; else print 'unidentified 192.168.60.2'; fi
}
refresh_ranges() { :; }
refresh_mainland() { :; }
client_processes() { if [[ "$MOCK_APPS" == yes ]]; then print "studio 1"; print "ai 2"; fi; }
eligible_addresses() { awk '$1!="203.0.113.94" && $1!="203.0.113.95"'; }
messaging_dns() { [[ " ${messaging_hosts[*]} " == *" work.weixin.qq.com "* ]] && echo 203.0.113.82; }
messaging_peers() {
  (( wechat )) && print -l f1 'n10.0.0.1:8->203.0.113.71:443' TST=ESTABLISHED f2 'n1:1->127.0.0.1:8080' f3 'n1:1->198.18.0.3:80' f4 'n1:1->203.0.113.99:443' TST=CLOSED f5 'n1:1->203.0.113.94:443' f6 'n1:1->203.0.113.95:443'
  (( wecom )) && print -l f7 'n10.0.0.1:9->203.0.113.72:8080' f8 'n10.0.0.1:9->203.0.113.22:443'
}
site_addresses() {
  print -r -- "$site_refresh $resource_refresh" >> "$state.checks"
  for h in "${domains[@]}"; do
    [[ "$h" == cdn-release.modao.cc ]] && print 203.0.113.11
    [[ "$h" == office.example.com ]] && print 203.0.113.22
    [[ "$h" == mp.weixin.qq.com ]] && print 203.0.113.52
    [[ "$h" == news.eu.weixin.qq.com ]] && print 203.0.113.53
    [[ "$h" == '*.'* || "$h" == weixin.qq.com ]] && print 203.0.113.54
  done
}
resource_addresses() {
  for h in "$@"; do
    case "$h" in
      fallback.example.com) print 203.0.113.28 ;;
      long.weixin.qq.com) print 203.0.113.81 ;;
      default.example.cn) print 203.0.113.22 ;;
      admin.qidian.qq.com) print 203.0.113.33 ;;
      qiyukf.nosdn.127.net) print 203.0.113.44 ;;
    esac
  done
}
netstat() { if [[ -f "$state" ]]; then awk '{print $1,$3,"UHS en0"}' "$state"; fi; }
route() {
  if [[ "$2" == get ]]; then
    if [[ "$3" == 192.168.8.53 && ! -f "$state.wrong" ]]; then print 'interface: en0'; else print 'interface: en21'; fi
  elif [[ "$2" == add && -f "$state.fail" ]]; then return 1
  else print -r -- "$*" >> "$state.actions"; fi
}
update_routes
"""
    assert 'case "$1" in\n  routes)' not in s
    initial=(w/'rules-initial.txt').read_text()
    def step(raw,expected,offline=False,apps=False,wifi="",named=None):
        if named is None:named="" if wifi else ssid("Demo-Office")
        rules.write_text(raw)
        r=subprocess.run(['/bin/zsh','-fc',s],env={'SSID_KEY':named,'MOCK_WIFI':wifi,'MOCK_APPS':'yes' if apps else 'no','MOCK_OFFLINE':'yes' if offline else 'no'},capture_output=True,text=True)
        assert r.returncode==0,(r.returncode,r.stderr)
        actual={line.split()[0] for line in (d/'state').read_text().splitlines()}
        print('mock route table',actual,r.stderr.rstrip())
        assert actual==set(expected),(actual,expected)
    step(initial,['203.0.113.11'])
    step(initial,['203.0.113.11'])
    changed=initial.replace('cdn-release.modao.cc','office.example.com').replace('30 300','60 120')
    step(changed,['203.0.113.22'])
    assert (d/'state.checks').read_text()=='30 300\n60 120\n'
    assert '-n delete -host 203.0.113.11 ' in (d/'state.actions').read_text()
    step(changed+'default default.example.cn\n',[])
    step('broken\n',[])
    step(initial,['203.0.113.11'])
    step(initial,[],True)
    print('PASS cached lookup, forced cache refresh, removed route, shared IP exclusion, damaged config, off-Wi-Fi fallback')
    from group_fixture import group,grouped
    base=grouped(initial,['site','studio','ai','default'])
    office=group('a'*32,'设计工具',['office.example.com'])
    default=group('b'*32,'默认策略',['office.example.com'],'default')
    step(base,[])
    step(base+office,['203.0.113.22'])
    step(base+office.replace('wifi 1','wifi 0'),[])
    step(base+office+default,[])
    step(base+default+office,[])
    step(base+office+default.replace('default 1','default 0'),['203.0.113.22'])
    step(base+office+default.replace('office.example.com','default.example.cn'),[])
    step(base+office,[],True)
    step(base+office,['203.0.113.22'])
    print('PASS custom Wi-Fi, toggle, name and shared address exclusion, order, off-Wi-Fi fallback and reconnect')

    wildcard=(base+group('a'*32,'Web',['*.weixin.qq.com mp,news.eu'])).replace('v2 ','v3 ',1)
    wildcard=''.join(row+(' any' if row.startswith('group ') and ' wifi ' in row else '')+'\n' for row in wildcard.splitlines())
    step(wildcard,['203.0.113.52','203.0.113.53'])
    step(wildcard+group('b'*32,'System',['mp.weixin.qq.com'],'default'),['203.0.113.53'])
    step(wildcard+group('b'*32,'System',['*.weixin.qq.com mp,news.eu'],'default'),[])
    step(wildcard.replace('mp,news.eu','mp'),['203.0.113.52'])
    step(wildcard.replace('mp,news.eu','mp').replace('wifi 1','wifi 0'),[])
    overrides.write_text('10.0.0.5 MP.weixin.qq.com.\n')
    step(wildcard,['203.0.113.53'])
    overrides.write_text('# empty\n')
    step(wildcard,['203.0.113.52','203.0.113.53'])
    step(base,[])
    print('PASS wildcard concrete DNS only, nested names, default priority, hosts, cache invalidation and removal')

    step(grouped(initial,['site']),[])
    step(grouped(initial,['site']),['203.0.113.33','203.0.113.44'],apps=True)
    step(grouped(initial,['site','studio']),['203.0.113.44'],apps=True)
    step(grouped(initial,['site','ai']),['203.0.113.33'],apps=True)
    step(base,[],apps=True)
    print('PASS built-in app process triggers and independent disable')

    step(initial,['203.0.113.11'])
    wx,ww=json.loads((root/'resources/messaging.json').read_text())
    def preset(p):
        return group(p['id'],p['name'],p['hosts'],icon=p['icon'])
    first,second=preset(wx),preset(ww)
    step(base+first+second,['203.0.113.71','203.0.113.72','203.0.113.81','203.0.113.82','203.0.113.22'])
    step(base+first+second+group('c'*32,'默认',['default.example.cn'],'default'),['203.0.113.71','203.0.113.72','203.0.113.81','203.0.113.82'])
    step(base+first+second.replace('wifi 1','wifi 0'),['203.0.113.71','203.0.113.81'])
    step(base+first.replace('wifi 1','wifi 0')+second,['203.0.113.72','203.0.113.82','203.0.113.22'])
    step(base+first.replace('wifi 1','default 1'),[])
    step(base+first+second,[],True)
    step(base+first+second,['203.0.113.71','203.0.113.72','203.0.113.81','203.0.113.82','203.0.113.22'])
    step(base,[])
    print('PASS messaging DNS, live peers, protected destinations, independent toggles, deletion and fallback')
    step(initial,['203.0.113.11'])
    marker.touch()
    before=(d/'state.checks').read_text()
    step(initial,[],apps=True)
    step(initial,[],True)
    step(initial,[])
    assert (d/'state.checks').read_text()==before
    marker.unlink()
    step(initial,['203.0.113.11'])
    print('PASS independent SMB routing, no public lookups, disconnect, re-enable')

    home='1'*64
    lab='2'*64
    foreign='3'*64
    h=home+' 192.168.8.1'
    b=lab+' 10.0.0.1'
    other=foreign+' 192.168.8.1'
    def scope(raw, keys):
        line, hosts=raw.split('\n',1)
        return line+' '+','.join(k+':V2lGaQ==' for k in keys)+'\n'+hosts
    multi=base.replace('v2 ','v3 ')+scope(office,[ssid('Demo-Office'),home,lab])+scope(first,[home])+scope(second,[lab])
    step(initial,[],wifi=h)
    step(initial,[],named='')
    step(initial,[],named=ssid('DEMO-TEST'))
    step(initial,['203.0.113.11'],named=ssid('DEMO-LAB'))
    step(base+office,[],wifi=h)
    step(multi,['203.0.113.22'])
    step(multi,['203.0.113.22','203.0.113.71','203.0.113.81'],wifi=h)
    assert all(row.endswith(' 192.168.8.1') for row in (d/'state').read_text().splitlines())
    step(multi,['203.0.113.22','203.0.113.72','203.0.113.82'],wifi=b)
    actions=(d/'state.actions').read_text()
    assert '-n delete -host 203.0.113.22 192.168.8.1' in actions
    assert '-n add -host 203.0.113.22 10.0.0.1 -ifp en0' in actions
    step(multi,[],wifi=other)
    step(multi+default,['203.0.113.71','203.0.113.81'],wifi=h)
    step(multi,[],offline=True)
    step(multi.replace(home,'broken'),[],wifi=h)
    step(multi.replace(home,'broken'),[])
    marker.touch()
    step(multi,[],wifi=h)
    step(multi,[])
    print('PASS Wi-Fi scopes, same-subnet mismatch, gateway replacement, invalid identity, SMB isolation')
    marker.unlink()
    any_wifi=base.replace('v2 ','v3 ')+office.replace('\n',' any\n',1)
    for network in (h,other,b,'unidentified 10.0.0.1'):
        step(any_wifi,['203.0.113.22'],wifi=network)
    step(any_wifi,['203.0.113.22'])
    step(any_wifi,[],offline=True)
    step(any_wifi.replace(' any\n',' any,office\n'),[],wifi=h)
    step(any_wifi+default,[],wifi=h)
    print('PASS wildcard, unnamed guest Wi-Fi, invalid mixed scope, precedence, offline')

    step(multi,['203.0.113.22','203.0.113.71','203.0.113.81'],wifi=other,named=home)
    step(multi,[],wifi=other,named='4'*64)
    step(multi,['203.0.113.22','203.0.113.72','203.0.113.82'],named=lab)
    print('PASS explicit SSIDs only on the same gateway')

    assert not (d/'state.scan').exists()
    def all_wifi(data):
        return ''.join(x.rstrip('\n')+(' any' if x.startswith('group ') and ' wifi ' in x else '')+'\n'
                       for x in data.replace('v2 ','v3 ',1).splitlines(True))
    ordinary=all_wifi(grouped(initial,['site','ai','studio'])+group('d'*32,'默认策略',['default.example.cn'],'default'))
    extra=ordinary.replace('v3 30 300\n','v4 30 300 cn\n')
    step(ordinary,[],wifi=h)
    assert not (d/'state.scan').exists()
    step(extra,['203.0.113.88'],wifi=h)
    assert (d/'state.scan').read_text()=='checked\n'
    step(extra,[],offline=True)
    step(extra.replace(' cn\n',' all\n'),[],wifi=h)
    step(ordinary,[],wifi=h)
    assert (d/'state.scan').read_text()=='checked\n'
    marker.touch()
    step(extra,[],wifi=h)
    assert (d/'state.scan').read_text()=='checked\n'
    marker.unlink()
    print('PASS opt-in peer detection, default shared IP exclusion, offline, disabled, unrecognized and reverting')
    step(any_wifi,['203.0.113.22'],wifi=h)
    overrides.write_text('# ignore\n203.0.113.18 other.example.com OFFICE.Example.COM. # alias\n')
    step(any_wifi,['203.0.113.18'],wifi=h)
    overrides.write_text('127.0.0.1 office.example.com\n')
    step(any_wifi,[],wifi=h)
    overrides.write_text('::1 office.example.com\n')
    step(any_wifi,[],wifi=h)
    overrides.write_text('203.0.113.22 default.example.cn\n')
    step(any_wifi+group('c'*32,'默认',['default.example.cn'],'default'),[],wifi=h)
    overrides.write_text('')
    step(any_wifi,['203.0.113.22'],wifi=h)
    count=len((d/'state.checks').read_text().splitlines())
    (d/'state.dns-generation').write_text('fresh\n')
    step(any_wifi,['203.0.113.22'],wifi=h)
    assert len((d/'state.checks').read_text().splitlines())==count+1
    print('PASS hosts overrides, aliases, private and IPv6 overrides, default exceptions, forced invalidation')

    policy=d/'state.policy'
    calls=d/'state.questions'
    dns=wildcard.replace('v3 30 300','v5 30 300 dns')
    assert not calls.exists() and not policy.exists()
    step(dns,['203.0.113.63'],wifi=h)
    assert policy.read_text().splitlines()[2]=='d.add SupplementalMatchDomains * mp.weixin.qq.com'
    assert set(calls.read_text().splitlines())=={'mp.weixin.qq.com','news.eu.weixin.qq.com'}
    step(dns,['203.0.113.63'],wifi=h)
    assert len(calls.read_text().splitlines())==2 and (d/'state.writes').read_text()=='set\n'
    step(dns,[],offline=True)
    assert not policy.exists()
    step(dns,['203.0.113.63'],wifi=h)
    marker.touch()
    step(dns,[],wifi=h)
    marker.unlink()
    assert not policy.exists()
    (d/'state.wrong').touch()
    step(dns,[],wifi=h)
    (d/'state.wrong').unlink()
    assert not policy.exists()
    (d/'state.fail').touch()
    step(dns,[],wifi=h)
    (d/'state.fail').unlink()
    assert not policy.exists()
    step(dns,['203.0.113.63'],wifi=h)
    overrides.write_text('::1 mp.weixin.qq.com\n')
    step(dns,[],wifi=h)
    assert not policy.exists()
    overrides.write_text('')
    step(dns+group('b'*32,'System',['child.mp.weixin.qq.com'],'default'),[],wifi=h)
    assert not policy.exists()
    step(dns.replace('mp,news.eu','news.eu')+group('b'*32,'Other',['other.example.com']).replace('\n',' any\n',1),['203.0.113.19'],wifi=h)
    assert not policy.exists()
    step(dns,['203.0.113.63'],wifi=h)
    step(wildcard,['203.0.113.52','203.0.113.53'],wifi=h)
    assert not policy.exists()
    step(dns.replace('*.weixin.qq.com mp,news.eu','fallback.example.com'),['203.0.113.28'],wifi=h)
    assert not policy.exists()
    combined=dns.replace('300 dns','300 cn-dns')
    step(combined,['203.0.113.63','203.0.113.88','203.0.113.22'],wifi=h)
    assert policy.exists()
    step(combined,[],offline=True)
    assert not policy.exists()
    policy.write_text('Foreign key\n')
    step(dns,['203.0.113.63'],wifi=h)
    step(dns,[],offline=True)
    assert policy.read_text()=='Foreign key\n'
    print('PASS scoped Wi-Fi DNS, cache, hosts, suffix conflict, failed route, mixed answers, disconnect, off and foreign ownership')

    # Check actual dual-source filtering without a network request.
    (d/'ranges').write_text('ipip 203.0.113.0/24\nbgp 203.0.113.0/25\n')
    (d/'google').write_text('goog 203.0.113.32/27\ncloud 203.0.113.40/32\n')
    part=(root/'backend/mainland-network').read_text().split('eligible_addresses() {',1)[1].split('# Match only',1)[0]
    fixture='zmodload zsh/datetime\nmainland_file=$1 prefix_file=$2 extra_cn=1\neligible_addresses() {'+part+'\nprint -l 203.0.113.8 203.0.113.40 203.0.113.35 203.0.113.170 1.1.1.1 | eligible_addresses'
    assert subprocess.check_output(['/bin/zsh','-fc',fixture,'fixture',d/'ranges',d/'google'],text=True).strip()=='203.0.113.8'
    print('PASS real address filter requires both data sets and rejects Google, single-source and unknown IPs')
