"""An inserted column cannot suppress good sheets or leave raw data in bad ones."""
import pathlib
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
import zipfile

NS = 'http://schemas.openxmlformats.org/spreadsheetml/2006/main'
REL = 'http://schemas.openxmlformats.org/officeDocument/2006/relationships'

with tempfile.TemporaryDirectory(prefix='xlsone-partial-') as directory:
    root = pathlib.Path(directory)
    def write(path, shifted):
        sheets = ['项目进度', '经营指标', '汇总异常说明'] + ([] if shifted else ['缺页测试'])
        with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
            z.writestr('[Content_Types].xml', '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="xml" ContentType="application/xml"/></Types>')
            z.writestr('xl/workbook.xml', f'<workbook xmlns="{NS}" xmlns:r="{REL}"><sheets>' + ''.join(f'<sheet name="{name}" sheetId="{i}" r:id="rId{i}"/>' for i, name in enumerate(sheets, 1)) + '</sheets></workbook>')
            z.writestr('xl/_rels/workbook.xml.rels', '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">' + ''.join(f'<Relationship Id="rId{i}" Target="worksheets/sheet{i}.xml" Type="{REL}/worksheet"/>' for i in range(1, len(sheets) + 1)) + '</Relationships>')
            for i, name in enumerate(sheets, 1):
                col = 'C' if shifted and name == '经营指标' else 'B'
                value = '20' if shifted else '10'
                z.writestr(f'xl/worksheets/sheet{i}.xml', f'<worksheet xmlns="{NS}"><sheetData><row r="1"><c r="A1" t="inlineStr"><is><t>项目</t></is></c><c r="{col}1" t="inlineStr"><is><t>万元</t></is></c></row><row r="2"><c r="A2" t="inlineStr"><is><t>收入</t></is></c><c r="{col}2"><v>{value}</v></c></row></sheetData></worksheet>')
    first, second, out = [root / n for n in ('甲&amp;.xlsx', '乙.xlsx', 'out.xlsx')]
    write(first, False)
    write(second, True)
    subprocess.run([sys.argv[1], '--partial-export', str(first), str(second), str(out)], check=True)
    with zipfile.ZipFile(out) as z:
        workbook = ET.fromstring(z.read('xl/workbook.xml'))
        rels = {r.attrib['Id']: r.attrib['Target'] for r in ET.fromstring(z.read('xl/_rels/workbook.xml.rels'))}
        values = {}
        for s in workbook.find(f'{{{NS}}}sheets'):
            target = rels[s.attrib[f'{{{REL}}}id']]
            xml = ET.fromstring(z.read('xl/' + target))
            values[s.attrib['name']] = xml
        assert values['项目进度'].find(f'.//{{{NS}}}v').text == '30'
        assert values['汇总异常说明'].find(f'.//{{{NS}}}v').text == '30'
        reports = [name for name in values if name.startswith('汇总异常说明') and name != '汇总异常说明']
        assert len(reports) == 1, 'Partial export must include an exception report with a unique name'
        report = ''.join(values[reports[0]].itertext())
        for text in ('经营指标', '缺页测试', '乙.xlsx', '列', '未汇总'):
            assert text in report, (text, report)
        for name in ('经营指标', '缺页测试'):
            assert values[name].find(f'.//{{{NS}}}v') is None, 'Unmerged source values must not look like totals'
            assert '未汇总' in ''.join(values[name].itertext())
        for path in ('[Content_Types].xml', 'xl/workbook.xml', 'xl/_rels/workbook.xml.rels'):
            ET.fromstring(z.read(path))
    print('Inserted-column partial export, missing sheets and exception name collision passed')
