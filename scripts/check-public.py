"""Scan the entire Git index, including unchanged files. Never print matched values."""
import base64
import hashlib
import json
from pathlib import Path
import re
import subprocess

root = Path(__file__).resolve().parents[1]

# Review both the visible UI and embedded metadata before updating a digest.
reviewed_screenshots = {
    b'docs/screenshots/network-en.png': '18d93ab15ebcede1540932acc27b1cf93bd8814017273cb999001cff84435a52',
    b'docs/screenshots/network-zh-Hant.png': '3620cc8f53fb830667aef026f1aeaf03cd1b93fabb19dbdb195ba5b99ce954b7',
    b'docs/screenshots/network.jpg': '219fdf4e7beac0a927d924e2ef84f765667f56cf554db7d4032b94c7d178a89c',
    b'docs/screenshots/network.png': '8e1750b6736604bf87f60c720301652fb691198c9a8d3e2eaa47a5b46a9638a8',
    b'docs/screenshots/overview-en.png': '4444af7237c227c02582ce8b24de9e39cbb31b971f259531f71764109ab5e441',
    b'docs/screenshots/overview-zh-Hant.png': 'ed73215a0b272e574f5e8e3fac279f2ec366a25fd6074593a65812caea33b685',
    b'docs/screenshots/overview.png': 'c355af6ded74a485e6ce55b8c343f06a78ce94e64e1ac24545b8de10a5ab6cea',
    b'docs/screenshots/setup-en.png': 'd1d78cbe17b342effe9aa90c6fa22ce10460974b0a53e0707666f7b239f6bf25',
    b'docs/screenshots/setup-zh-Hant.png': '854232d4337f7f0e03eb45ebc25586769cd6aed208f4def681de6aac4a8fd267',
    b'docs/screenshots/setup.png': '89506587e488b2fc1924cebb39a628097a628740c468da76ad08f812630cafd9',
    b'docs/screenshots/share-en.png': '5d48938bab17edfc569e650d4414e7c4edce469931764bdb8c30c2f01fbeaaa6',
    b'docs/screenshots/share-zh-Hant.png': '30064be09a20753eb114cd43c1048756bb52420725ff705b228a60428ffc8abc',
    b'docs/screenshots/share.png': '138912117e97dc41fe9f9278dc0583bfcc76a369f59b5596b60d83cd5256efa7',
    b'docs/screenshots/wechat-en.png': '915372fe40f758766507f1457f9d576d5d368a0b601c83684500a924e714c5d4',
    b'docs/screenshots/wechat-zh-Hant.png': '5b7b2c34804a7f73c9f1120f01db835dc1c4898677ef760c2a6da533740d9c00',
    b'docs/screenshots/wechat.jpg': 'd1c9e3df017f611150b218d121640ee8e478c63a4410267eaca961a031898574',
    b'docs/screenshots/wechat.png': 'ab512572fbcba50b19aaaa0bbe74f36a7b2fee7256cc7fe954f4a3d347c40a82',
    b'docs/screenshots/wifi-en.png': 'f244879c9fa06845e4f3429902a98806b216dc4c7a95d76049ad4fdcc83c7d98',
    b'docs/screenshots/wifi-zh-Hant.png': '9cea960ff5258f254ce52582b666ce88fd79989f10a167f64bfec99073c8d232',
    b'docs/screenshots/wifi.png': '1b2d5fb0eb3ac2cf9cb020cc4cd9555da8cf11e0517d74ab26494f016334864e',
}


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
    if b'\0' in data or path.startswith(b'docs/screenshots/'):
        if reviewed_screenshots.get(path) != hashlib.sha256(data).hexdigest():
            print(f'{name}: review binary content or changed screenshot')
            issues += 1
        continue
    for label, pattern in patterns.items():
        if pattern.search(path) or pattern.search(data):
            print(f'{name}: {label}')
            issues += 1
if issues:
    raise SystemExit(f'发现 {issues} 项需要复核。')
print(f'已检查 Git 索引中的 {len(entries)} 个文件，未命中已配置的敏感信息规则。')
