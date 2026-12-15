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
    s,dispatch=(w/'config-network').read_text().split('case "$1" in\n  routes)')
    s=s.replace('/private/var/db/local.netswitch.rules',str(rules)).replace('/private/var/run/local.netswitch.routes',str(d/'state')).replace(')" == 0 ]]',f')" == {os.getuid()} ]]').replace('(( EUID == 0 ))',f'(( EUID == {os.getuid()} ))')
    s=s.replace("/private/var/db/local.netswitch.shares",str(d/"bindings"))
    overrides=d/'hosts'
    overrides.write_text('# empty\n')
    s=s.replace('/private/etc/hosts',str(overrides))
    marker=d/"share-only"
    s=s.replace("/private/var/db/local.netswitch.share-only",str(marker))
    s=s.replace('/usr/sbin/lsof -nP -a -u 501 -i4 -FpnT','fake_all_peers')
    s=s.replace('/usr/bin/xargs -n 6 -P 6 /usr/bin/dig +short +time=1 +tries=1 2>/dev/null','default_answers_fixture')
    assert '/usr/sbin/lsof -nP -a -u 501' not in s
    s+=r"""
ipconfig() {
  case "$2" in
    en5) print 192.168.8.12 ;;
    en6) print 192.0.2.12 ;;
    en0) print 192.168.8.11 ;;
  esac
}
scutil() {
  if [[ "$1" == --dns ]]; then
    print -rl -- 'DNS configuration' 'resolver #1' '  nameserver[0] : 192.168.8.1' '  if_index : 8 (en0)' \
      'DNS configuration (for scoped queries)' 'resolver #1' '  nameserver[0] : 192.0.2.53' '  if_index : 9 (en21)' \
      'resolver #2' '  nameserver[0] : fe80::1%en0' '  nameserver[1] : 192.168.8.53' '  if_index : 8 (en0)'
    print -rl -- 'resolver #3' '  nameserver[0] : 192.168.8.53'
    [[ ! -f "$state.secondary" ]] || print '  nameserver[1] : 192.168.8.54'
    print -rl -- '  if_index : 5 (en5)' \
      'resolver #4' '  nameserver[0] : 192.0.2.53' '  if_index : 6 (en6)'
    return
  fi
  local line key cmd owner rev names dev gw server

  while read -r line; do
    cmd=${line%% *}; key=${line##* }
    case "$cmd" in
      list) [[ ! -f "$state.policy" ]] || print "subKey [0] = $dns_prefix-1/DNS" ;;
      show)
        case "$key" in
          Setup:*|State:*/IPv4)
            case "$key" in
              */11111111-*/?*) dev=en5 gw=192.168.8.1 ;;
              */22222222-*/?*) dev=en6 gw=192.0.2.1 ;;
              *) continue ;;
            esac
            [[ ! -f "$state.$dev.off" ]] || continue
            if [[ "$key" == Setup:* ]]; then
              print -rl -- "DeviceName : $dev" "Hardware : Ethernet"
            else
              print -rl -- "InterfaceName : $dev" "Router : $gw" 'Addresses : <array> {' "0 : $(ipconfig getifaddr "$dev")"
            fi ;;
          *) print "<dictionary> {"; cat "$state.policy" ;;
        esac ;;
      d.add)
        case "$line" in
          *NetSwitchOwner*) owner=$key ;;
          *NetSwitchRevision*) rev=$key ;;
          *SupplementalMatchDomains\ *) names=$line ;;
          *ServerAddresses*) server=$key ;;
          *InterfaceName*) dev=$key ;;
        esac ;;
      set)
        print -r -- "$server $dev $names" >> "$state.dns-links"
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
      virtual.example.com)
        if [[ -f "$state.recovered" ]]; then print "$name 203.0.113.65"
        elif [[ "$dns_server" == 192.168.8.54 ]]; then print "$name 203.0.113.66"
        else print "$name 198.18.0.4"; print "$name 198.19.255.255"; fi ;;
      mixed.example.com) print "$name 203.0.113.69"; print "$name 198.19.0.7" ;;
      internal.example.com) print "$name 192.168.4.5" ;;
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
share_identity() { return 1; }
default_answers_fixture() {
  local host
  while read -r host; do
    [[ "$host" != private.example.com ]] || print 192.168.45.33
    [[ "$host" != default.example.cn ]] || print 203.0.113.22
  done
}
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
      virtual.example.com) print -rl -- 203.0.113.67 203.0.113.94 198.18.0.4 10.0.0.1 | public_addresses ;;
      internal.example.com|mixed.example.com) print 203.0.113.68 ;;
      long.weixin.qq.com) print 203.0.113.81 ;;
      default.example.cn) print 203.0.113.22 ;;
      admin.qidian.qq.com) print 203.0.113.33 ;;
      qiyukf.nosdn.127.net) print 203.0.113.44 ;;
    esac
  done
}
netstat() {
  if [[ -f "$state" ]]; then
    awk '$1~/\// {sub(/[.]0[.]0\/16$/,"/16",$1); print $1,$3,"UGSc",$4;next} {print $1,$3,"UHS",$4}' "$state"
  fi
  [[ ! -f "$state.extra" ]] || cat "$state.extra"
}
route() {
  if [[ "$2" == get ]]; then
    if [[ "$3" == -ifscope && "$4" == en5 && "$5" == (192.168.8.53|192.168.8.54) ]]; then print 'interface: en5'
    elif [[ "$3" == 192.0.2.53 ]]; then print 'interface: en6'
    elif [[ "$3" == 192.168.8.53 && ! -f "$state.wrong" ]]; then print 'interface: en0'
    else print 'interface: en21'; fi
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
    assert all(row.endswith(' 192.168.8.1 en0') for row in (d/'state').read_text().splitlines())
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

    def ips(items,network='wifi',key='a'):
        header=group(key*32,'IP',network=network).rstrip()
        if network=='wifi': header+=' any'
        return header+'\n'+''.join('ip '+item+'\n' for item in items)
    empty=all_wifi(base)
    lan=empty+ips(['192.168.0.0/16','192.168.60.9','10.20.1.3'])
    targets=['192.168.0.0/16','10.20.1.3']
    step(lan,targets,wifi=h)
    actions=(d/'state.actions').read_text()
    check=s.removesuffix('update_routes\n')+'case "$1" in\n  routes)'+dispatch
    assert set(subprocess.check_output(['/bin/zsh','-fc',check,'fixture','check'],
                                       text=True,env={'MOCK_WIFI':h}).splitlines())==set(targets)
    assert '-n add -net 192.168.0.0/16 192.168.8.1 -ifp en0' in actions
    assert '-n add -host 10.20.1.3 192.168.8.1 -ifp en0' in actions
    step(lan,targets,wifi=h)
    assert (d/'state.actions').read_text()==actions
    step(lan,targets,wifi=b)
    assert '-n delete -net 192.168.0.0/16 192.168.8.1' in (d/'state.actions').read_text()
    step(lan,[],offline=True)
    step(lan.replace('wifi 1','wifi 0'),[],wifi=h)
    scoped=lan.replace(' any\nip ',f' {home}:V2lGaQ==\nip ')
    step(scoped,[],wifi=other)
    step(scoped,targets,wifi=h)
    marker.touch()
    step(lan,[],wifi=h)
    marker.unlink()
    step(lan+ips(['192.168.0.0/16','10.20.0.0/16'],'default','b'),[],wifi=h)
    step(lan+ips(['192.168.0.0/17'],'default','b'),['192.168.128.0/17','10.20.1.3'],wifi=h)
    step(lan+'ip 0.0.0.0/0\n',[],wifi=h)
    oversized=empty+ips(['10.0.0.0/8'])+ips([f'10.{i}.0.1' for i in range(100)],'default','b')
    step(oversized,[],wifi=h)
    print('PASS compact LAN routes, overlap, scope, gateway changes, offline, share-only and invalidation')

    from ipaddress import ip_network
    def subtract(network,*exceptions):
        remaining=[ip_network(network)]
        for ip in exceptions:
            ex=ip_network(ip)
            remaining=[sub for r in remaining for sub in (r.address_exclude(ex) if ex.subnet_of(r) else [r])]
        return [str(r).split('/32')[0] for r in remaining]
    small=empty+ips(['192.168.45.0/24'])
    exception=small+ips(['192.168.45.20'],'default','b')
    parts=subtract('192.168.45.0/24','192.168.45.20')
    step(exception,parts,wifi=h)
    step(small+group('c'*32,'DNS',['private.example.com'],'default'),
         subtract('192.168.45.0/24','192.168.45.33'),wifi=h)
    overrides.write_text('192.168.45.20 private.example.com\n')
    step(small+group('c'*32,'DNS',['private.example.com'],'default'),parts,wifi=h)
    overrides.write_text('')
    (d/'bindings').write_text('shares1\n'+'b'*64+' en0 SG9tZQ== 0 20 192.168.45.20 files\n')
    step(small,parts,wifi=h)
    (d/'bindings').unlink()
    step(empty,[],wifi=h)
    (d/'state.extra').write_text('192.168.45 link#4 UCS en0\n10/8 link#9 UCS en21\n172.16/16 192.168.8.1 UGSc en0\n')
    step(small+ips(['192.168.45.1','10.22.0.0/16','172.16.0.0/16','192.168.8.1'],key='c'),[],wifi=h)
    (d/'state.extra').unlink()
    print('PASS default address, DNS and hosts exceptions, bound shares, connected networks and foreign routes')

    question_log=calls.read_bytes()
    numeric=empty.replace('v3 30 300','v5 30 300 dns')+ips(['203.0.113.94','203.0.113.22','192.168.42.1'])
    step(numeric,['203.0.113.22','192.168.42.1'],wifi=h)
    assert calls.read_bytes()==question_log and '203.0.113.22' not in (d/'state.cn-dns').read_text()
    step(numeric+ips(['203.0.113.22'],'default','b'),['192.168.42.1'],wifi=h)
    step(numeric+group('b'*32,'DNS',['default.example.cn'],'default'),['192.168.42.1'],wifi=h)
    step(any_wifi+ips(['203.0.113.22'],'default','b'),[],wifi=h)
    step(extra+ips(['203.0.113.88'],'default','b'),[],wifi=h)
    app=empty.replace('studio wifi 0','studio wifi 1').replace('host abtest-tx-beijing-01.saas.sensorsdata.cn','ip 10.3.4.5')
    step(app,[],wifi=h)
    step(app,['10.3.4.5','203.0.113.33'],wifi=h,apps=True)
    step(app,['203.0.113.33'],wifi=h)
    step(empty,[],wifi=h)
    print('PASS direct public IP filtering, no DNS lookup or caching of literals, app lifetime and default overrides')

    # Ethernet and Wi-Fi deliberately share their gateway and DNS. Only
    # the service and BSD interface distinguish a change of physical path.
    policy.unlink(missing_ok=True)
    cable='net-11111111-1111-1111-1111-111111111111'
    tablet='net-22222222-2222-2222-2222-222222222222'
    v6=empty.replace('v3 30 300','v6 30 300 standard')
    wifi_group=group('a'*32,'Wireless',['mp.weixin.qq.com']).replace('\n',' any\n',1)
    wired_group=group('b'*32,'Ethernet',['office.example.com'],cable)
    usb_group=group('c'*32,'USB',['cdn-release.modao.cc'],tablet)
    three=v6+wifi_group+wired_group+usb_group
    def interfaces():
        return {row.split()[0]:row.split()[3] for row in (d/'state').read_text().splitlines()}
    links={'203.0.113.52':'en0','203.0.113.22':'en5','203.0.113.11':'en6'}
    for missing in (None,'en5','en6','en0',None):
        expected={ip:dev for ip,dev in links.items() if dev!=missing}
        if missing:(d/f'state.{missing}.off').touch()
        step(three,expected,wifi=h,offline=missing=='en0')
        assert interfaces()==expected
        if missing:(d/f'state.{missing}.off').unlink()
    step(v6+wifi_group+wired_group,['203.0.113.52','203.0.113.22'],wifi=h)
    assert not (d/('state.cn-dns.'+tablet)).exists()
    (d/'state.actions').write_text('')
    step(v6+wifi_group+wired_group.replace(cable,'wifi').replace('\n',' any\n',1),['203.0.113.52','203.0.113.22'],wifi=h)
    actions=(d/'state.actions').read_text()
    assert '-n delete -host 203.0.113.22 192.168.8.1 -ifp en5' in actions
    assert '-n add -host 203.0.113.22 192.168.8.1 -ifp en0' in actions
    # One physical route per address, independent of group order.
    conflict=wifi_group.replace('mp.weixin.qq.com','office.example.com')
    for groups in (conflict+wired_group,wired_group+conflict):
        step(v6+groups,['203.0.113.22'],wifi=h)
        assert interfaces()=={'203.0.113.22':'en5'}
    step(three+ips(['203.0.113.22'],'default','d'),['203.0.113.52','203.0.113.11'],wifi=h)
    step(three.replace(cable,'net-en5'),[],wifi=h)
    step(three.replace('v6 30 300 standard','v3 30 300'),[],wifi=h)
    step(three.replace('office.example.com','accounts.google.com'),[],wifi=h)
    step(three.replace(cable,cable+';bad'),[],wifi=h)
    step(v6+ips(['192.168.40.0/24'],cable)+ips(['10.4.2.1'],tablet,'b'),['192.168.40.0/24','10.4.2.1'],offline=True)
    assert interfaces()=={'192.168.40.0/24':'en5','10.4.2.1':'en6'}
    step(three,links,wifi=h)
    marker.touch()
    step(three,[],wifi=h)
    marker.unlink()
    print('PASS three uplinks, every pair, duplicate gateways, service migration, disconnect, scopes and safe withdrawal')

    dns_three=three.replace('300 standard','300 dns').replace('cdn-release.modao.cc','usb.example.com')
    s=s.replace('mp.weixin.qq.com) print', 'usb.example.com) print "$name 203.0.113.64" ;;\n      mp.weixin.qq.com) print',1)
    (d/'state.dns-links').write_text('')
    step(dns_three,['203.0.113.63','203.0.113.22','203.0.113.64'],wifi=h)
    assert set((d/'state.dns-links').read_text().splitlines())=={
        f'{server} {dev} d.add SupplementalMatchDomains * {host}' for server,dev,host in [
            ('192.168.8.53','en0','mp.weixin.qq.com'),('192.168.8.53','en5','office.example.com'),
            ('192.0.2.53','en6','usb.example.com')]}
    step(dns_three+ips(['203.0.113.22'],'default','d'),['203.0.113.63','203.0.113.64'],wifi=h)
    step(empty,[],wifi=h)
    print('PASS simultaneous per-service DNS including two interfaces on the same resolver')

    split=v6.replace('300 standard','300 dns')+wired_group
    fake=split.replace('office.example.com','virtual.example.com')
    step(fake,['203.0.113.67'],wifi=h)
    assert interfaces()=={'203.0.113.67':'en5'} and not policy.exists()
    step(fake+ips(['203.0.113.67'],'default','d'),[],wifi=h)
    step(split.replace('office.example.com','internal.example.com'),[],wifi=h)
    step(split.replace('office.example.com','mixed.example.com'),['203.0.113.69'],wifi=h)
    assert not policy.exists()
    step(fake,['203.0.113.67'],wifi=h)
    (d/'state.en5.off').touch()
    step(fake,[],wifi=h)
    (d/'state.en5.off').unlink()
    print('PASS virtual-only DNS uses filtered system addresses on the requested interface, private and mixed answers stay isolated')

    (d/'state.secondary').touch()
    step(fake,['203.0.113.66'],wifi=h)
    assert interfaces()=={'203.0.113.66':'en5'}
    assert (d/'state.dns-links').read_text().splitlines()[-1]=='192.168.8.54 en5 d.add SupplementalMatchDomains * virtual.example.com'
    questions=calls.read_bytes()
    step(fake,['203.0.113.66'],wifi=h)
    assert calls.read_bytes()==questions and policy.exists()
    (d/'state.secondary').unlink()
    step(fake,['203.0.113.67'],wifi=h)
    assert not policy.exists()
    (d/'state.recovered').touch()
    (d/'state.dns-generation').write_text('recover\n')
    step(fake,['203.0.113.65'],wifi=h)
    assert (d/'state.dns-links').read_text().splitlines()[-1]=='192.168.8.53 en5 d.add SupplementalMatchDomains * virtual.example.com'
    step(empty,[],wifi=h)
    print('PASS same-link secondary resolver, cached publication, removal and primary recovery')

    # Check actual dual-source filtering without a network request.
    (d/'ranges').write_text('ipip 203.0.113.0/24\nbgp 203.0.113.0/25\n')
    (d/'google').write_text('goog 203.0.113.32/27\ncloud 203.0.113.40/32\n')
    part=(root/'backend/mainland-network').read_text().split('eligible_addresses() {',1)[1].split('# Match only',1)[0]
    fixture='zmodload zsh/datetime\nmainland_file=$1 prefix_file=$2 extra_cn=1\neligible_addresses() {'+part+'\nprint -l 203.0.113.8 203.0.113.40 203.0.113.35 203.0.113.170 1.1.1.1 | eligible_addresses'
    assert subprocess.check_output(['/bin/zsh','-fc',fixture,'fixture',d/'ranges',d/'google'],text=True).strip()=='203.0.113.8'
    print('PASS real address filter requires both data sets and rejects Google, single-source and unknown IPs')
