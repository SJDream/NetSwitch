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
            with target.open('x') as f:
                f.write(render(path.read_text()))
            target.chmod(path.stat().st_mode & 0o755)
    (root / '.build').mkdir(exist_ok=True)
    for name in ('Makefile', 'resources', '.build'):
        (tree / name).symlink_to(root / name)
    result = subprocess.run(['/usr/bin/make', sys.argv[1]], cwd=tree,
                            env=dict(os.environ, NETSWITCH_OUTPUT_ROOT=str(root)))
    sys.exit(result.returncode)
