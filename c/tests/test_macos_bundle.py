"""Install to a private directory and smoke-test the actual relocatable bundle."""
import json
import os
import plistlib
import re
from pathlib import Path
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory(prefix='xlsone-bundle-smoke-') as directory:
    root = Path(directory)
    subprocess.run(['cmake', '--install', sys.argv[1], '--prefix', str(root)], check=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    app = root / 'xlsOne.app'
    rules = json.loads((app / 'Contents/Resources/rules/aggregation.json').read_text(encoding='utf-8'))
    assert set(rules['locales']) == {'zh-CN', 'ja-JP', 'en', 'zh-TW'}
    subprocess.run(['codesign', '--verify', '--deep', '--strict', str(app)], check=True)
    with (app / 'Contents/Info.plist').open('rb') as stream:
        declared = plistlib.load(stream)['LSMinimumSystemVersion']
    version = lambda value: (tuple(int(part) for part in value.split('.')) + (0, 0, 0))[:3]
    for binary in [app / 'Contents/MacOS/xlsOne', *(app / 'Contents/Frameworks').glob('*.dylib')]:
        load_commands = subprocess.check_output(['otool', '-l', str(binary)], text=True)
        for minimum in re.findall(r'minos\s+([0-9.]+)', load_commands):
            assert version(declared) >= version(minimum), f'Bundle claims macOS {declared}, but {binary.name} requires {minimum}'
    image = root / 'smoke.bmp'
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', XLSONE_SCREENSHOT_PATH=str(image), XLSONE_SCREENSHOT_DIALOG='ai')
    result = subprocess.run([str(app / 'Contents/MacOS/xlsOne')], env=env, capture_output=True, timeout=20)
    assert result.returncode == 0, f'Installed app startup failed ({result.returncode}): {result.stderr.decode(errors="replace")}'
    assert image.exists() and image.stat().st_size > 1000, 'Installed app did not render'
    print('Installed bundle: signature, dependency relocation and AI settings startup passed')
