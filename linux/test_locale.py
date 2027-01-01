"""Check embedded translations and language selection in fresh processes."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

catalog = Path(__file__).with_name('locale.hpp').read_text(encoding='utf-8')
entries = re.findall(r'^inline constexpr Message (\w+)\{(.*)\};$', catalog, re.M)
assert entries and len(entries) == catalog.count('inline constexpr Message ')
for key, values in entries:
    row = json.loads('[' + values + ']')
    assert len(row) == 3 and all(s.strip() for s in row), key
    markers = [sorted(re.findall(r'%\d+', s)) for s in row]
    assert markers[0] == markers[1] == markers[2], key

with tempfile.TemporaryDirectory() as temp:
    settings = Path(temp) / 'panZip' / 'panZip.ini'
    settings.parent.mkdir()
    for code, locale, expected in [
        ('zh-CN', 'C', '密码为空'),
        ('zh-TW', 'C', '密碼為空'),
        ('en', 'zh_CN.UTF-8', 'The password is empty'),
        ('auto', 'zh_HK.UTF-8', '密碼為空'),
        ('auto', 'zh_CN.UTF-8', '密码为空'),
        ('auto', 'C', 'The password is empty'),
    ]:
        settings.write_text('[General]\nlanguage=' + code + '\n', encoding='utf-8')
        env = dict(os.environ, XDG_CONFIG_HOME=temp, LC_ALL=locale)
        proc = subprocess.run([sys.argv[1], '--password-stdin', '--test', 'sample.zip'],
                              env=env, input=b'\n', capture_output=True, timeout=10)
        assert proc.returncode == 1 and expected.encode() in proc.stderr, (code, locale, proc.stderr)
print('Embedded translations, placeholders and startup language PASS')
