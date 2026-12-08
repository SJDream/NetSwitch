"""Build a local macOS bundle without writing any installed system component."""
from pathlib import Path
import argparse
import hashlib
import os
import plistlib
import shutil
import subprocess
import tempfile
import zipfile

SOURCE = Path(__file__).resolve().parents[1]
ROOT = Path(os.environ.get("NETSWITCH_OUTPUT_ROOT", SOURCE))
APP = ROOT / '网络分流开关.app'
ICON = Path('/System/Library/CoreServices/CoreTypes.bundle/Contents/Resources/GenericNetworkIcon.icns')
PLIST = SOURCE / 'src' / 'Info.plist'
INFO = plistlib.loads(PLIST.read_bytes())
BINARY = Path('Contents/MacOS') / INFO['CFBundleExecutable']


def run(*command):
    subprocess.run(command, cwd=SOURCE, check=True)


def hashes(folder):
    return {f.relative_to(folder): hashlib.sha256(f.read_bytes()).hexdigest()
            for f in folder.rglob('*') if f.is_file()}


def verify(folder):
    if not os.access(folder / BINARY, os.X_OK):
        raise SystemExit(f'缺少可执行文件 {folder / BINARY}')
    run('/usr/bin/codesign', '--verify', '--deep', folder)


def compile_bundle(target):
    content = target / 'Contents'
    (content / 'Resources').mkdir(parents=True)
    (target / BINARY).parent.mkdir()
    for lang in ('zh-Hans', 'zh-Hant', 'en'):
        folder = lang + '.lproj'
        destination = content / 'Resources' / folder
        destination.mkdir()
        for name in (['InfoPlist'] if lang == 'zh-Hans' else ['InfoPlist', 'Localizable']):
            asset = name + '.strings'
            shutil.copyfile(SOURCE / 'resources' / folder / asset, destination / asset)
    for asset in ('icons.json', 'LICENSE.txt'):
        source = SOURCE / 'resources' / 'Lucide' / asset
        destination = content / 'Resources' / 'Lucide' / asset
        destination.parent.mkdir(exist_ok=True)
        shutil.copyfile(source, destination)
    shutil.copyfile(PLIST, content / 'Info.plist')
    shutil.copyfile(ICON, content / 'Resources/Network.icns')
    run('/usr/bin/clang', '-arch', 'arm64', '-arch', 'x86_64', '-fobjc-arc', '-O2', '-Wall', '-Wextra',
        '-Wno-deprecated-declarations', '-mmacosx-version-min=12.0',
        '-I', '.build/generated', '-framework', 'AppKit', '-framework', 'CoreWLAN', '-framework', 'CoreLocation', '-framework', 'SystemConfiguration', '-framework', 'Security', '-framework', 'NetFS', 'src/NetworkSwitch.m',
        '-o', target / BINARY)
    run('/usr/bin/codesign', '--force', '--sign', '-', '--identifier',
        INFO['CFBundleIdentifier'], target)
    run('/usr/bin/codesign', '--verify', '--deep', '--strict', target)


def publish(built):
    # Copy within the project volume before replacing the previous bundle.
    with tempfile.TemporaryDirectory(dir=ROOT / '.build') as folder:
        stage = Path(folder) / APP.name
        shutil.copytree(built, stage, copy_function=shutil.copyfile)
        (stage / BINARY).chmod(0o755)
        verify(stage)
        if hashes(stage) != hashes(built):
            raise SystemExit('暂存应用校验失败，未替换原应用。')
        previous = Path(folder) / 'previous.app'
        if APP.exists():
            old = plistlib.loads((APP / 'Contents/Info.plist').read_bytes())
            if old.get('CFBundleIdentifier') != INFO['CFBundleIdentifier']:
                raise SystemExit('目标位置存在其他应用，未覆盖。')
            verify(APP)
            digest = hashes(APP)[BINARY]
            backup = ROOT / 'archive' / ('app-' + digest[:16] + '.zip')
            backup.parent.mkdir(exist_ok=True)
            if not backup.exists():
                with zipfile.ZipFile(backup, 'x', zipfile.ZIP_DEFLATED) as z:
                    for f in APP.rglob('*'):
                        z.write(f, f.relative_to(ROOT))
            with zipfile.ZipFile(backup) as z:
                if z.testzip() or any(z.read(str(f.relative_to(ROOT))) != f.read_bytes()
                                       for f in APP.rglob('*') if f.is_file()):
                    raise SystemExit('旧版应用备份校验失败，未覆盖。')
            APP.rename(previous)
        try:
            stage.rename(APP)
            verify(APP)
        except BaseException:
            if APP.exists():
                APP.rename(stage)
            if previous.exists():
                previous.rename(APP)
            raise


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--verify', action='store_true', help='仅重建并比较现有应用')
    args = parser.parse_args()
    if APP.is_symlink():
        raise SystemExit('项目中的应用路径为链接，为保护原文件已停止。')
    with tempfile.TemporaryDirectory(prefix='NetSwitch-', dir='/private/tmp') as tmp:
        built = Path(tmp) / APP.name
        compile_bundle(built)
        if APP.exists() and hashes(built) == hashes(APP):
            verify(APP)
            print('重建结果与现有应用逐文件一致，签名有效。')
        elif args.verify:
            raise SystemExit('构建产物与项目中的应用不同，请检查源码和编译工具版本。')
        else:
            publish(built)
        print(APP, INFO['CFBundleShortVersionString'], hashes(built)[BINARY])
