"""Bind the reviewed legacy scripts to per-login templates before embedding them.

No machine inputs are read at build time. At launch the app supplies a numeric
UID, a validated interface name, a shell-quoted home and an XML-escaped home.
Always replace embedded payloads and hashes *before* transforming shell text.
"""
import base64
import hashlib
import re


def sha(text):
    return hashlib.sha256(text.encode()).hexdigest()


def b64(text):
    return base64.b64encode(text.encode()).decode()


def fresh_rules(initial):
    result = ['v3 30 300']
    for key, name, icon in zip(('site', 'studio', 'ai', 'default'),
                               ('常用网站', '墨刀', '墨刀 AI', '默认网络'),
                               ('globe', 'square.on.square', 'sparkles', 'arrow.triangle.branch')):
        wifi = key != 'default'
        result.append(f'group {key} {"wifi" if wifi else "default"} 1 {icon} {b64(name)}' +
                      (' any' if wifi else ''))
        result.extend('host ' + line.split()[1] for line in initial.splitlines()
                      if line.startswith(key + ' '))
    return '\n'.join(result) + '\n'


def templates(root, helper, helper55, helper54, helper53, helper52, helper51, mount, mount50, core, installer, shares, probe, initial):
    backend = root / 'backend'
    jobs = [(root / 'launchd' / ('local.netswitch.' + label + '.plist')).read_text()
            for label in ('routes', 'mount')]
    prefix = 'local.netswitch.u@UID@'
    home = '/Users/sampleuser'
    # Keep the legacy build and its verified hashes separate from portable jobs.
    old_reader = (backend / 'known-wifi.zsh').read_text()
    reader = (backend / 'account-wifi.zsh').read_text() + old_reader[old_reader.index('# Match explicit'):]
    def adapt(s):
        s = s.replace(old_reader, reader)
        if 'mount_client() {' in s:
            start = s.index('  local app=', s.index('mount_client() {'))
            end = s.index('  [[ -x "$app"', start)
            s = s[:start] + '''  local app
  IFS= read -r app < @HOME@'/Library/Application Support/NetSwitchSupport/reader' || return 1
  [[ "$app" == /*.app/Contents/MacOS/NetworkSwitch ]] || return 1
''' + s[end:]
        s = s.replace(sha(helper55), '@HELPER_UPLINK_SHA@')
        s = s.replace(sha(helper54), '@HELPER_IP_SHA@')
        s = s.replace(sha(helper53), '@HELPER_DNS_SHA@')
        s = s.replace(sha(helper52), '@HELPER_WILDCARD_SHA@')
        s = s.replace(sha(helper51), '@HELPER_PREVIOUS_SHA@')
        s = s.replace(sha(mount50), '@AGENT_PREVIOUS_SHA@')
        if 'update_routes() {' in s:
            # A system job persists across logout. An inactive session only
            # withdraws destinations already owned by its own ledgers.
            s = s.replace('update_routes() {', 'update_routes() {\n  local inactive=no\n  console_active || inactive=yes')
            s = s.replace('  plan_routes\n', '  [[ "$inactive" == no ]] && plan_routes\n  console_active || wanted=()\n')
            s = s.replace('  identity=$(routing_identity) ||', '  [[ "$inactive" == no ]] && identity=$(routing_identity) ||', 1)
            s = s.replace('if [[ "$(routing_identity)" == "$identity" ]]', 'if console_active && [[ "$(routing_identity)" == "$identity" ]]')
            s = s.replace('if [[ -e "$profiles" || -L "$profiles" ]]', 'if console_active && [[ -e "$profiles" || -L "$profiles" ]]')
            s = s.replace('for addr in "${(@k)wanted}"; do', 'console_active || wanted=()\n  for addr in "${(@k)wanted}"; do')
            s = s.replace('for ip in "${(@k)target}"; do', 'for ip in "${(@k)target}"; do\n    console_active || break')
            s = s.replace('update_routes() {', 'console_active() { [[ "$(stat -f %u /dev/console)" == @UID@ ]]; }\nupdate_routes() {')
        for original, token in [(helper,'HELPER'),(mount,'AGENT'),(initial,'INITIAL')]:
            s = s.replace(b64(original), '@' + token + '_DATA@')
            s = s.replace(sha(original), '@' + token + '_SHA@')
        for job, name in zip(jobs, ('ROUTES','MOUNT')):
            s = s.replace(sha(job), '@' + name + '_PLIST_SHA@')
        s = s.replace('local.netswitch', prefix)
        s = s.replace('/private/var/db/' + prefix + '.', '/private/var/db/' + prefix + '/config.')
        s = s.replace('/Application Support/NetSwitchSupport/', '/Application Support/NetSwitchSupport/u@UID@/')
        s = s.replace("'" + home + "/Library/Application Support/", "@HOME@'/Library/Application Support/")
        s = s.replace(home + '/', '@HOME@/')
        s = re.sub(r'(?<![0-9a-zA-Z])501(?![0-9a-zA-Z])', '@UID@', s)
        s = re.sub(r'\ben0\b','@WIFI@',s)
        s = s.replace('sampleuser', '{account}')
        s = s.replace('[[ ! -f /private/var/db/' + prefix + '/config.shares ]] || automount=yes',
                      'if [[ -f /private/var/db/' + prefix + '/config.shares ]] && '
                      'grep -q "^[0-9a-f]" /private/var/db/' + prefix + '/config.shares; then automount=yes; fi')
        # No example SMB destination or old shortcut is part of a new account.
        if 'mounted() {' in s:
            s = s[:s.index('mounted() {')] + s[s.index('if [[ "$1" == status ]]'):]
            s = s[:s.index('  mounted &&')] + '  print no; print no\n' + s[s.index('  { route -n get default'):]
        s = s.replace('server=192.168.50.20\n','')
        if '# The standalone' in s:
            s = s[:s.index('# The standalone')] + s[s.index('action=$1 key='):]
        # hosts is system-wide, so serialize writes across all account namespaces.
        s = s.replace('"$base.hosts-lock"', '/private/var/run/local.netswitch.hosts-lock')
        if home in s or 'sampleuser' in s or '192.168.50.20' in s:
            raise ValueError('Unbound legacy reference in account template')
        return s

    def job_template(s):
        return s.replace('local.netswitch',prefix).replace(home,'@XML_HOME@').replace(
            '/NetSwitchSupport/', '/NetSwitchSupport/u@UID@/')

    return dict(portableRules=fresh_rules(initial), routeTemplate=adapt(helper), uplinkRouteTemplate=adapt(helper55), ipRouteTemplate=adapt(helper54), dnsRouteTemplate=adapt(helper53), wildcardRouteTemplate=adapt(helper52), previousRouteTemplate=adapt(helper51),
                agentTemplate=adapt(mount), previousAgentTemplate=adapt(mount50), switchTemplate=adapt(core),
                ruleSaveTemplate=adapt(installer), shareSaveTemplate=adapt(shares),
                probeTemplate=adapt(probe), hostsTemplate=adapt((backend/'hosts.zsh').read_text()),
                routeJobTemplate=job_template(jobs[0]), agentJobTemplate=job_template(jobs[1]),
                setupTemplate=(backend/'install-account.zsh').read_text())
