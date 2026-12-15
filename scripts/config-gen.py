from pathlib import Path
import json, re, hashlib,base64
root = Path(__file__).resolve().parents[1]
backend = root / 'backend'
w = root / '.build' / 'generated'
w.mkdir(parents=True, exist_ok=True)
original=(backend/'mainland-network').read_text()
v2='62ecf9361d5124f5a40471c42d0c4b0af6a328076e54bc55f850ff9856f32ad0'
v47='ce0368a277055e46f8d2199b5ca7b7cbb800b9cdeadd2698ca4780189e0557fa'
v46='a4cd3e130c1c7d6dfc73ab58b6abd907fc68c283e3708b2a8948ca7d6c5362b2'
mount46='36c42294cfd3dcc4ae9f05521e4f54f26c1dc819c08aeeb42708a3083c2930ad'
groups=[re.search(r'^'+n+r'=\((.*?)\)',original,re.S|re.M).group(1).split() for n in ['domains','studio_hosts','ai_hosts','default_hosts']]
initial='v1 30 300\n'+''.join(f'{k} {d}\n' for k,ds in zip(['site','studio','ai','default'],groups) for d in ds)
(w/'rules-initial.txt').write_text(initial)
presets=json.loads((root/'resources'/'messaging.json').read_text())
wx,ww=[p['id'] for p in presets]
if wx == ww or not all(re.fullmatch('[0-9a-f]{32}', key) for key in (wx,ww)):
    raise SystemExit('Invalid messaging identifiers')
reader=(backend/'rules-reader.zsh').read_text()
imported='|'.join(hashlib.sha256(('netswitch.ssid.v1:'+s).encode()).hexdigest() for s in ('Demo-Office','DEMO-LAB'))
def bind_reader(source):
    return source.replace('@IMPORTED_SSIDS@',imported).replace('@WECHAT@',wx).replace('@WECOM@',ww)
reader=bind_reader(reader)
v42='153f54f5fe2e54c3a555f18970e4473081668c9932b313c60d08b42286747984'
protectedRE=re.search("blocked_re='(.*)'",reader).group(1)
protected=[h for h in groups[3] if re.search(protectedRE,h)]
protection='protected_hosts=( '+' '.join(protected)+' )\n'
ip_rules=(backend/'ip-rules.zsh').read_text()
reader=protection+ip_rules+reader
reader53=protection+bind_reader((root/'scripts/rules-reader-v53.zsh').read_text())
reader52=protection+bind_reader((root/'scripts/rules-reader-v52.zsh').read_text())
reader51=protection+bind_reader((root/'scripts/rules-reader-v51.zsh').read_text())
start=original.index('domains=(')
end=original.index('state=/private',start)
v40='3699f6aefe09e38638b7d72703ee3171686d8d01329a1457b5d1d9d4bbf6af51'
v45='79941e95b51dd85d90c62221b1f84fd19a16eac83b5525121274bc3b4203eb63'
v44='9a6633c0afecf9afcf66fbc6b0d6f78457d07f6362d35d3708bbe12500999286'
v43='ecf2913e38cbf14e34f4755fdad0bfc459f0342eecdb116529c0a815582ae814'
identity=(backend/'wifi-identity.zsh').read_text()+(backend/'known-wifi.zsh').read_text()
shares=(backend/'shares.zsh').read_text()
share_functions=identity+shares
agent_base=(backend/'netswitch-mount').read_text()+share_functions
# The 5.0 digest depends on UID, home and Wi-Fi device. Reconstruct its exact
# bytes only for the upgrade allowlist, never for execution.
mount50=agent_base+(root/'scripts/mount-v50.zsh').read_text()
session=(backend/'share-session.zsh').read_text()
mount=agent_base+session+(backend/'share-agent.zsh').read_text()
(w/'mount-network').write_text(mount)
inventory=(backend/'inventory.zsh').read_text()
# Retain the installed baseline's address filters and resolvers. Multi-network
# reconciliation is maintained as normal shell source, not string patches.
shared=original[end:]
shared=shared.replace('site_addresses() {','site_addresses() {\n  (( ${#domains} )) || return 0')
legacy_inventory=(root/'scripts/inventory-v53.zsh').read_text()
def route_program(parser,routes,inventory_source=legacy_inventory):
    return '\n'.join([original[:start],parser,'rules_file=/private/var/db/local.netswitch.rules',
                  shared,identity,shares,(backend/'share-routes.zsh').read_text(),(backend/'messaging.zsh').read_text(),
                  routes.replace('# INVENTORY',inventory_source)])
dns_store=(backend/'dns-store.zsh').read_text()
dns=dns_store+(backend/'split-dns.zsh').read_text()
routes=(backend/'routes.zsh').read_text().replace('# SPLIT_DNS',dns).replace('# IP_ROUTES',(backend/'ip-routes.zsh').read_text())
helper=route_program(reader,routes,inventory)
# Reconstruct old, account-specific bytes for the upgrade allowlist only.
dns55=dns_store+(root/'scripts/split-dns-v55.zsh').read_text()
routes55=(root/'scripts/routes-v55.zsh').read_text().replace('# SPLIT_DNS',dns55).replace('# IP_ROUTES',(backend/'ip-routes.zsh').read_text())
helper55=route_program(reader,routes55,inventory)
v55=hashlib.sha256(helper55.encode()).hexdigest()
def frozen54(part):
    return (root/f'scripts/{part}-v54.zsh').read_text()
dns54=frozen54('dns-store')+frozen54('split-dns')
reader54=protection+ip_rules+bind_reader(frozen54('rules-reader'))
routes54=frozen54('routes').replace('# SPLIT_DNS',dns54).replace('# IP_ROUTES',(backend/'ip-routes.zsh').read_text())
helper54=route_program(reader54,routes54,frozen54('inventory'))
v54=hashlib.sha256(helper54.encode()).hexdigest()
helper53=route_program(reader53,(root/'scripts/routes-v53.zsh').read_text().replace('# SPLIT_DNS',dns54))
v53=hashlib.sha256(helper53.encode()).hexdigest()
helper52=route_program(reader52,(root/'scripts/routes-v52.zsh').read_text())
v52=hashlib.sha256(helper52.encode()).hexdigest()
helper51=helper52.replace(reader52,reader51,1)
v51=hashlib.sha256(helper51.encode()).hexdigest()
(w/'config-network').write_text(helper)
(w/'check-reader.zsh').write_text(reader)
def digest(s):return hashlib.sha256(s.encode()).hexdigest()
def b64(s):return base64.b64encode(s.encode()).decode()
def embed(n,v):
    literal = '@' + json.dumps(v,ensure_ascii=False)
    runtime = {'core','initialRules','networkV4','networkV55','networkV54','networkV53','networkV52','networkV51','mountV50','mountCurrent','saveRulesCode','shareProbe','saveSharesCode','hostsCode'}
    if n in runtime:
        return (f'#if defined(NETSWITCH_TEST_FIXTURE) || NETSWITCH_PROFILE_BUILD\n'
                f'static NSString *{n} = {literal};\n#else\nstatic NSString *{n};\n#endif\n')
    return f'static NSString *const {n} = {literal};\n'
legacy='44e2e67a20654276682b82858dddf7a317a5a61f3f8fe9806bd0ae0e64d09be0'
installer=(backend/'save-rules.zsh').read_text().replace('# READER',reader).replace('@V2@',v2).replace('@V3@',legacy).replace('@V40@',v40).replace('@V42@',v42).replace('@V43@',v43).replace('@V44@',v44).replace('@V45@',v45).replace('@V46@',v46).replace('@V47@',v47).replace('@V55@',v55).replace('@V54@',v54).replace('@V53@',v53).replace('@V52@',v52).replace('@V51@',v51).replace('@V4@',digest(helper)).replace('@HELPER@',b64(helper)).replace('@INITIAL@',b64(initial))
schedule = (backend/'schedule.zsh').read_text()
for name in ('routes', 'mount'):
    plist = root / 'launchd' / ('local.netswitch.' + name + '.plist')
    schedule = schedule.replace('@' + name.upper() + '_HASH@', digest(plist.read_text()))
installer = installer.replace('# SCHEDULE', schedule)
(w/'save-built.zsh').write_text(installer)
(w/'RuleData.h').write_text(''.join(embed(*p) for p in [('initialRules',initial),('networkV2',v2),('networkV3',legacy),('networkV40',v40),('networkV42',v42),('networkV43',v43),('networkV44',v44),('networkV45',v45),('networkV46',v46),('networkV47',v47),('networkV55',v55),('networkV54',v54),('networkV53',v53),('networkV52',v52),('networkV51',v51),('mountV46',mount46),('mountV50',digest(mount50)),('mountCurrent',digest(mount)),('messagingJSON',json.dumps(presets,ensure_ascii=False)),('networkV4',digest(helper)),('protectedPattern',protectedRE),('saveRulesCode',installer)]))

core=(backend/'switch-core.zsh').read_text()
core=core.replace('# IP_RULES',ip_rules).replace('# DNS_STORE',dns_store).replace('# INVENTORY',inventory).replace('# SHARE_FUNCTIONS','').replace('@V2@',v2).replace('@V3@',legacy).replace('@V40@',v40).replace('@V42@',v42).replace('@V43@',v43).replace('@V44@',v44).replace('@V45@',v45).replace('@V46@',v46).replace('@V47@',v47).replace('@V55@',v55).replace('@V54@',v54).replace('@V53@',v53).replace('@V52@',v52).replace('@V51@',v51).replace('@V4@',digest(helper))
core=core.replace('@HELPER@',b64(helper)).replace('@INITIAL@',b64(initial))
(w/'switch-built.zsh').write_text(core)
(w/'SwitchCore.h').write_text(embed('core',core))

# The independent share transaction never rewrites the group data.
switch=(backend/'switch-core.zsh').read_text()
prologue=switch.split('mounted() {')[0].replace('# SHARE_FUNCTIONS',share_functions)
prologue+=switch[switch.index('fail() {'):switch.index('restore_job() {')]
share_save=prologue+(backend/'save-shares.zsh').read_text().replace('# CHECK_JOBS',schedule.split('reload_job() {')[0])
for name,val in {'V3':legacy,'V40':v40,'V42':v42,'V43':v43,'V44':v44,'V45':v45,'V46':v46,'V47':v47,'V55':v55,'V54':v54,'V53':v53,'V52':v52,'V51':v51,'MOUNT46':mount46,'V4':digest(helper),
                  'OLD_MOUNT':'b84aafed6d1e9e9f99c9f81a6289bcd85374a0957b9387f3c34fc1d89fac8d79',
                  'MOUNT50':digest(mount50),'NEW_MOUNT':digest(mount),'HELPER':b64(helper),'AGENT':b64(mount)}.items():
    share_save=share_save.replace('@'+name+'@',val)
(w/'save-shares-built.zsh').write_text(share_save)
probe=original[:start]+share_functions+session+(backend/'share-probe.zsh').read_text()
(w/'share-probe.zsh').write_text(probe)
(w/'ShareData.h').write_text(embed('shareProbe',probe)+embed('saveSharesCode',share_save))
(w/'HostsData.h').write_text(embed('hostsCode',(backend/'hosts.zsh').read_text()))

# A private profile build keeps the previously installed, independently hashed
# deployment. The public app initializes its own scripts from account templates.
import os
from portable import templates
private = bool(os.environ.get('NETSWITCH_OUTPUT_ROOT')) and os.environ.get('NETSWITCH_LEGACY_PROFILE') == '1'
header = '#define NETSWITCH_PROFILE_BUILD ' + str(int(private)) + '\n'
if not private:
    values = templates(root, helper, helper55, helper54, helper53, helper52, helper51, mount, mount50, core, installer, share_save, probe, initial)
    header += ''.join(embed(k,v) for k,v in values.items())
(w/'PortableData.h').write_text(header)
