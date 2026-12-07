"""Scan the entire Git index, including unchanged files. Never print matched values."""
import base64
import hashlib
import json
from pathlib import Path
import re
import subprocess

root = Path(__file__).resolve().parents[1]


def git(*args):
    return subprocess.check_output(['git', *args], cwd=root)


checks = {
    'private key': rb'-----BEGIN (?:[A-Z0-9 ]+ )?PRIVATE KEY-----',
    'access token': rb'\b(?:gh[pousr]_[a-z0-9]{30,}|github_pat_[a-z0-9_]{40,}|(?:AKIA|ASIA)[A-Z0-9]{16}|sk-[a-z0-9_-]{24,}|xox[baprs]-[a-z0-9-]{12,})',
    'credential assignment': rb'''\b(?:api[_-]?key|password|passwd|client[_-]?secret|access[_-]?token)["']?\s*[:=]\s*["']?[a-z0-9+_/.-]{8,}''',
    'URL credentials': rb'\b(?:https?|smb|ssh)://[^/\s:@]+:[^/\s@]+@',
    'personal path': rb'/Users/(?!sampleuser/|Shared/)[a-z0-9_.-]+/',
    'hardware address': rb'\b(?!02:00:00:00:00:01\b)(?:[0-9a-f]{2}:){5}[0-9a-f]{2}\b',
}
profile = root / '.local/profile.json'
if profile.exists():
    # Check the private mapping, including encoded names used by saved Wi-Fi rules.
    values = json.loads(profile.read_text()).values()
    terms = set()
    for value in values:
        if len(value) < 4:
            continue
        raw = value.encode()
        terms.add(rb'(?<![a-z0-9])' + re.escape(raw) + rb'(?![a-z0-9])')
        terms.add(re.escape(base64.b64encode(raw)))
        terms.add(hashlib.sha256(b'netswitch.ssid.v1:' + raw).hexdigest().encode())
    if terms:
        checks['local profile'] = b'|'.join(terms)
patterns = {label: re.compile(expr, re.I) for label, expr in checks.items()}
entries = git('ls-files', '--stage', '-z').split(b'\0')[:-1]
if not entries:
    raise SystemExit('暂存区没有文件。请先添加要检查的源码。')
issues = 0
for i, entry in enumerate(entries, 1):
    header, path = entry.split(b'\t', 1)
    mode, oid, stage = header.split()
    name = f'index entry {i}' if any(p.search(path) for p in patterns.values()) else path.decode(errors='replace')
    if stage != b'0' or mode not in (b'100644', b'100755'):
        print(f'{name}: review non-regular or unresolved entry')
        issues += 1
        continue
    if re.search(rb'(^|/)(?:\.local|\.build|archive|diagnostics|[^/]+\.app)(/|$)|(^|/)\.env($|\.(?!example$))|\.(?:pem|key|p12|pfx|zip|bak|log|pcapng?|har|csv)$', path, re.I):
        print(f'{name}: review private file type or location')
        issues += 1
        continue
    data = git('cat-file', 'blob', oid.decode())
    if b'\0' in data:
        print(f'{name}: review binary content')
        issues += 1
        continue
    for label, pattern in patterns.items():
        if pattern.search(path) or pattern.search(data):
            print(f'{name}: {label}')
            issues += 1
if issues:
    raise SystemExit(f'发现 {issues} 项需要复核。')
print(f'已检查 Git 索引中的 {len(entries)} 个文件，未命中已配置的敏感信息规则。')
