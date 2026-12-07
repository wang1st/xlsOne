import pathlib, subprocess, sys, tempfile, zipfile
with tempfile.TemporaryDirectory(prefix='xlsone-ai-xlsx-') as directory:
    directory=pathlib.Path(directory)
    common={
      '[Content_Types].xml':'<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="xml" ContentType="application/xml"/></Types>',
      'xl/workbook.xml':'<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheets><sheet name="Report" sheetId="1" r:id="rId1"/></sheets></workbook>',
      'xl/_rels/workbook.xml.rels':'<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Target="worksheets/sheet1.xml" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet"/></Relationships>',
      'xl/styles.xml':'<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><cellXfs count="2"><xf numFmtId="0"/><xf numFmtId="10"/></cellXfs></styleSheet>'}
    def write(name,xml):
        with zipfile.ZipFile(directory/name,'w',zipfile.ZIP_DEFLATED) as z:
            for path,text in common.items(): z.writestr(path,text)
            z.writestr('xl/worksheets/sheet1.xml','<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">'+xml+'</worksheet>')
    write('formula.xlsx','<dimension ref="A1:B4"/><sheetData><row r="1"><c r="A1" t="inlineStr"><is><t>项目</t></is></c><c r="B1" t="inlineStr"><is><t>金额</t></is></c></row><row r="2"><c r="A2" t="inlineStr"><is><t>收入</t></is></c><c r="B2"><f>1+2</f></c></row><row r="3"><c r="B3" t="e"><v>#DIV/0!</v></c></row><row r="4"><c r="B4"><f>1+2</f><v>3</v></c></row></sheetData>')
    for name,value in [('first.xlsx','.8'),('second.xlsx','.9')]:
        write(name,'<dimension ref="A1:C2"/><sheetData><row r="1"><c r="A1" t="inlineStr"><is><t>项目</t></is></c><c r="B1" t="inlineStr"><is><t>完成率</t></is></c></row><row r="2"><c r="A2" t="inlineStr"><is><t>完成</t></is></c><c r="B2" s="1"><f>0.8</f><v>'+value+'</v></c><c r="C2" s="1"/></row></sheetData>')
    subprocess.run([sys.argv[1],*[str(directory/n) for n in ['formula.xlsx','first.xlsx','second.xlsx','out.xlsx']]],check=True)
    with zipfile.ZipFile(directory/'out.xlsx') as z:
        xml=z.read('xl/worksheets/sheet1.xml').decode()
        assert '<f>' not in xml and '<v>0.85</v>' in xml
