# -*- coding: utf-8 -*-
"""Мінімальна бібліотека генерації document.xml у стилі шаблону ЛР (Times New Roman 14, рамка/штамп у футері)."""
import re, struct
from xml.sax.saxutils import escape

TNR = '<w:rFonts w:eastAsia="Times New Roman" w:cs="Times New Roman"/>'
CODE_FONT = '<w:rFonts w:eastAsia="Courier New" w:cs="Courier New" w:ascii="Courier New" w:hAnsi="Courier New"/>'


class Doc:
    def __init__(self):
        self.body = []
        self.images = []   # (rid, filename, path)
        self._id = 100

    # ---------- inline ----------
    def runs(self, text, size=28, bold=False, italic=False):
        """Розбір розмітки: **жирний**, `код`, _курсив_ не підтримується (лише ** і `)."""
        out = []
        for part in re.split(r'(\*\*.+?\*\*|`.+?`)', text):
            if not part:
                continue
            b, c = bold, False
            if part.startswith('**') and part.endswith('**'):
                part, b = part[2:-2], True
            elif part.startswith('`') and part.endswith('`'):
                part, c = part[1:-1], True
            rpr = (CODE_FONT if c else TNR) + ('<w:b/><w:bCs/>' if b else '') + \
                  ('<w:i/><w:iCs/>' if italic else '') + \
                  f'<w:sz w:val="{size - 2 if c else size}"/><w:szCs w:val="{size - 2 if c else size}"/>'
            out.append(f'<w:r><w:rPr>{rpr}</w:rPr><w:t xml:space="preserve">{escape(part)}</w:t></w:r>')
        return ''.join(out)

    def _p(self, inner, before=0, after=60, jc='both', first=0, left=0, hanging=0, keep=False, line=240, pagebreak=False):
        ind = ''
        if first or left or hanging:
            ind = '<w:ind' + (f' w:left="{left}"' if left else '') + (f' w:firstLine="{first}"' if first else '') + \
                  (f' w:hanging="{hanging}"' if hanging else '') + '/>'
        return (f'<w:p><w:pPr><w:pStyle w:val="Normal"/>{"<w:keepNext/>" if keep else ""}'
                f'{"<w:pageBreakBefore/>" if pagebreak else ""}'
                f'<w:spacing w:lineRule="auto" w:line="{line}" w:before="{before}" w:after="{after}"/>{ind}'
                f'<w:jc w:val="{jc}"/></w:pPr>{inner}</w:p>')

    # ---------- блоки ----------
    def title(self, text):
        self.body.append(self._p(self.runs(text, bold=True), after=40, jc='center'))

    def para(self, text):
        self.body.append(self._p(self.runs(text), first=567))

    def h1(self, text, pagebreak=False):
        self.body.append(self._p(self.runs(text, bold=True), before=200, after=80, jc='start', keep=True, pagebreak=pagebreak))

    def h2(self, text):
        self.body.append(self._p(self.runs(text, bold=True), before=140, after=60, jc='start', keep=True))

    def label(self, text):
        self.body.append(self._p(self.runs(text, size=24, bold=True, italic=True), before=80, after=40, jc='start', keep=True))

    def bullet(self, text, level=0):
        self.body.append(self._p(self.runs('– ' + text), left=567 + level * 283, hanging=283, after=30))

    def small(self, text):
        self.body.append(self._p(self.runs(text, size=24, italic=True), after=60, jc='center'))

    def code(self, text, size=20, per_row=45):
        lines = text.replace('\t', '    ').split('\n')
        rows = [lines[i:i + per_row] for i in range(0, len(lines), per_row)]
        trs = []
        for ri, rl in enumerate(rows):
            paras = ''.join(
                f'<w:p><w:pPr><w:pStyle w:val="Normal"/><w:spacing w:lineRule="auto" w:line="240" w:before="0" w:after="0"/>'
                f'<w:jc w:val="start"/></w:pPr><w:r><w:rPr>{CODE_FONT}<w:sz w:val="{size}"/><w:szCs w:val="{size}"/></w:rPr>'
                f'<w:t xml:space="preserve">{escape(l) if l else " "}</w:t></w:r></w:p>' for l in rl)
            top = 'single' if ri == 0 else 'nil'
            bot = 'single' if ri == len(rows) - 1 else 'nil'
            trs.append(
                '<w:tr><w:trPr></w:trPr><w:tc><w:tcPr><w:tcW w:w="9366" w:type="dxa"/><w:tcBorders>'
                f'<w:top w:val="{top}" w:sz="4" w:space="0" w:color="C5CED6"/>'
                '<w:start w:val="single" w:sz="4" w:space="0" w:color="C5CED6"/>'
                f'<w:bottom w:val="{bot}" w:sz="4" w:space="0" w:color="C5CED6"/>'
                '<w:end w:val="single" w:sz="4" w:space="0" w:color="C5CED6"/></w:tcBorders>'
                f'<w:shd w:color="auto" w:fill="F4F7FA" w:val="clear"/></w:tcPr>{paras}</w:tc></w:tr>')
        self.body.append(
            '<w:tbl><w:tblPr><w:tblW w:w="9366" w:type="dxa"/><w:jc w:val="start"/><w:tblInd w:w="0" w:type="dxa"/>'
            '<w:tblLayout w:type="fixed"/><w:tblCellMar><w:top w:w="60" w:type="dxa"/><w:start w:w="80" w:type="dxa"/>'
            '<w:bottom w:w="60" w:type="dxa"/><w:end w:w="80" w:type="dxa"/></w:tblCellMar></w:tblPr>'
            '<w:tblGrid><w:gridCol w:w="9366"/></w:tblGrid>' + ''.join(trs) + '</w:tbl>')
        self.body.append(self._p('', after=60))

    def table(self, header, rows, widths, size=22):
        total = sum(widths)
        def cell(txt, w, head=False):
            fill = 'E8EEF7' if head else 'FFFFFF'
            border = ''.join(f'<w:{s} w:val="single" w:sz="4" w:space="0" w:color="8896A5"/>' for s in ('top', 'start', 'bottom', 'end'))
            paras = ''.join(
                f'<w:p><w:pPr><w:pStyle w:val="Normal"/><w:spacing w:lineRule="auto" w:line="240" w:before="0" w:after="0"/><w:jc w:val="start"/></w:pPr>'
                f'{self.runs(t, size=size, bold=head)}</w:p>' for t in str(txt).split('\n'))
            return (f'<w:tc><w:tcPr><w:tcW w:w="{w}" w:type="dxa"/><w:tcBorders>{border}</w:tcBorders>'
                    f'<w:shd w:color="auto" w:fill="{fill}" w:val="clear"/></w:tcPr>{paras}</w:tc>')
        trs = ['<w:tr><w:trPr><w:cantSplit/><w:tblHeader/></w:trPr>' + ''.join(cell(h, w, True) for h, w in zip(header, widths)) + '</w:tr>']
        for r in rows:
            trs.append('<w:tr><w:trPr><w:cantSplit/></w:trPr>' + ''.join(cell(c, w) for c, w in zip(r, widths)) + '</w:tr>')
        self.body.append(
            f'<w:tbl><w:tblPr><w:tblW w:w="{total}" w:type="dxa"/><w:jc w:val="start"/><w:tblInd w:w="0" w:type="dxa"/>'
            '<w:tblLayout w:type="fixed"/><w:tblCellMar><w:top w:w="40" w:type="dxa"/><w:start w:w="80" w:type="dxa"/>'
            '<w:bottom w:w="40" w:type="dxa"/><w:end w:w="80" w:type="dxa"/></w:tblCellMar></w:tblPr><w:tblGrid>' +
            ''.join(f'<w:gridCol w:w="{w}"/>' for w in widths) + '</w:tblGrid>' + ''.join(trs) + '</w:tbl>')
        self.body.append(self._p('', after=60))

    def image(self, path, width_cm, caption=None):
        with open(path, 'rb') as f:
            head = f.read(24)
        wpx, hpx = struct.unpack('>II', head[16:24])
        cx = int(width_cm * 360000)
        cy = int(cx * hpx / wpx)
        self._id += 1
        rid = f'rIdImg{self._id}'
        name = f'image{self._id}.png'
        self.images.append((rid, name, path))
        drawing = (
            f'<w:r><w:drawing><wp:inline distT="0" distB="0" distL="0" distR="0"><wp:extent cx="{cx}" cy="{cy}"/>'
            f'<wp:docPr id="{self._id}" name="{name}"/><wp:cNvGraphicFramePr/>'
            '<a:graphic xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main">'
            '<a:graphicData uri="http://schemas.openxmlformats.org/drawingml/2006/picture">'
            '<pic:pic xmlns:pic="http://schemas.openxmlformats.org/drawingml/2006/picture">'
            f'<pic:nvPicPr><pic:cNvPr id="{self._id}" name="{name}"/><pic:cNvPicPr/></pic:nvPicPr>'
            f'<pic:blipFill><a:blip r:embed="{rid}"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill>'
            f'<pic:spPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="{cx}" cy="{cy}"/></a:xfrm>'
            '<a:prstGeom prst="rect"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic>'
            '</wp:inline></w:drawing></w:r>')
        self.body.append(self._p(drawing, before=60, after=20, jc='center', keep=bool(caption)))
        if caption:
            self.small(caption)

    def render(self, template_xml):
        head = template_xml[:template_xml.index('<w:body>') + len('<w:body>')]
        sect = template_xml[template_xml.index('<w:sectPr>'):]
        return head + ''.join(self.body) + sect
