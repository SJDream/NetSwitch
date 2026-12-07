"""Run a Make target with trusted, machine-specific build inputs."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
profile = json.loads((root / '.local/profile.json').read_text())
if not isinstance(profile, dict) or not profile or not all(
    key and isinstance(value, str) for key, value in profile.items()
):
    raise SystemExit('Expected a nonempty map of literal strings in .local/profile.json')

# Single pass, longest match first. Never interpret values as regex or shell code here.
pattern = re.compile('|'.join(map(re.escape, sorted(profile, key=len, reverse=True))))


def render(text):
    return pattern.sub(lambda match: profile[match[0]], text)


# Preserve the order of existing site mappings without shipping placeholder rules.
site_keys = ('erp.example.com', 'issues.example.com', 'doc.example.com')
local_sites = [profile[key] for key in site_keys if key in profile]
if any(not re.fullmatch(r'[A-Za-z0-9.-]+', host) for host in local_sites):
    raise SystemExit('Expected plain hostnames for local site mappings')


with tempfile.TemporaryDirectory(prefix='NetSwitch-profile-') as tmp:
    tree = Path(tmp)
    for directory in ('backend', 'launchd', 'scripts', 'src', 'tests', 'tools'):
        (tree / directory).mkdir()
        for path in (root / directory).iterdir():
            if not path.is_file() or path.name.startswith('.') or path.is_symlink():
                continue
            name = render(path.name)
            if not name or Path(name).name != name or name in ('.', '..'):
                raise SystemExit('Invalid filename in local profile')
            target = tree / directory / name
            content = render(path.read_text())
            if directory == 'backend' and path.name == 'mainland-network' and local_sites:
                start = content.index('domains=(\n') + len('domains=(\n')
                content = content[:start] + '  ' + ' '.join(local_sites) + '\n' + content[start:]
            with target.open('x') as f:
                f.write(content)
            target.chmod(path.stat().st_mode & 0o755)
    (root / '.build').mkdir(exist_ok=True)
    for name in ('Makefile', 'resources', '.build'):
        (tree / name).symlink_to(root / name)
    result = subprocess.run(['/usr/bin/make', sys.argv[1]], cwd=tree,
                            env=dict(os.environ, NETSWITCH_OUTPUT_ROOT=str(root),
                                     NETSWITCH_LEGACY_PROFILE='1' if 'sampleuser' in profile or
                                     'local.netswitch' in profile else '0'))
    sys.exit(result.returncode)
