"""Check every static UI lookup and the data-driven icon and preset names."""
import json
from pathlib import Path
import re
import subprocess

root = Path(__file__).resolve().parents[1]
resources = root / 'resources'


def strings(language, name):
    path = resources / (language + '.lproj') / (name + '.strings')
    return json.loads(subprocess.check_output(
        ['/usr/bin/plutil', '-convert', 'json', '-o', '-', path]))


for language in ('zh-Hans', 'zh-Hant', 'en'):
    info = strings(language, 'InfoPlist')
    for key in ('CFBundleName', 'CFBundleDisplayName', 'NSLocationUsageDescription',
                'NSLocationWhenInUseUsageDescription'):
        assert info[key].strip(), (language, key)

english = strings('en', 'Localizable')
traditional = strings('zh-Hant', 'Localizable')
assert english.keys() == traditional.keys()
required = set()
for path in (root / 'src').glob('*'):
    if path.suffix in ('.h', '.m'):
        required.update(json.loads(s) for s in re.findall(r'L\(@("(?:[^"\\]|\\.)*")\)', path.read_text()))
for entry in json.loads((resources / 'Lucide/icons.json').read_text()):
    required.update((entry['title'], entry['category']))
for preset in json.loads((resources / 'messaging.json').read_text()):
    required.add(preset['name'])
required.update(('常用网站', '墨刀', '墨刀 AI', '默认网络'))
assert required <= english.keys(), 'Missing UI translation'
for key, value in english.items():
    assert not re.search('[一-龥]', value), key
    for translation in (value, traditional[key]):
        assert translation.strip() and re.findall(r'%(?:lu|ld|@)', key) == re.findall(r'%(?:lu|ld|@)', translation), key
print(f'PASS {len(english)} translations per language, format arguments and permission descriptions')
