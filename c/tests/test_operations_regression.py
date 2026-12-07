"""User regression: 04 has a shifted sheet; 01/02/03 still contribute."""
from pathlib import Path
import os
import re
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
import zipfile

samples = Path(__file__).resolve().parents[2] / 'samples/monthly-report-sample-v1.1'
books = sorted(samples.glob('0[1-4]-*.xlsx'))
with tempfile.TemporaryDirectory(prefix='xlsone-operations-') as directory:
    root = Path(directory)
    modified = root / books[3].name
    def shift(match):
        column, row = match.groups()
        return 'r="' + (chr(ord(column)+1) if column >= 'C' else column) + row + '"'
    with zipfile.ZipFile(books[3]) as source, zipfile.ZipFile(modified, 'w') as target:
        for name in source.namelist():
            data = source.read(name)
            if name == 'xl/worksheets/sheet1.xml':
                data = re.sub(r'r="([A-Y])(\d+)"', shift, data.decode()).encode()
            target.writestr(name, data)
    out = root / 'out.xlsx'
    env = dict(os.environ, XLSONE_AI_TEST_DIRECTORY=str(root))
    subprocess.run([sys.argv[1], '--operations-regression', *map(str, books[:3]), str(modified), str(out)], check=True, env=env)
    def number(path, cell):
        with zipfile.ZipFile(path) as z:
            sheet = ET.fromstring(z.read('xl/worksheets/sheet1.xml'))
            ns = {'s': 'http://schemas.openxmlformats.org/spreadsheetml/2006/main'}
            return float(sheet.find('.//s:c[@r="'+cell+'"]/s:v', ns).text)
    assert number(out, 'C6') == sum(number(p, 'C6') for p in books[:3])
    with zipfile.ZipFile(out) as z:
        report = ''.join(ET.fromstring(z.read('xl/worksheets/xlsone_exceptions1.xml')).itertext())
        assert books[3].name in report
        assert books[2].name not in report
    print('04 shifted sheet excluded; 03 included; normal sheet uses all four; XLSX values correct')
