#!/usr/bin/env python3
"""PDF manual with an interface tour. Usage: python3 tools/make_manual.py <mockup.html (unused, kept for the workflow)> docs/manual.txt <out.pdf>
Reads docs/tour/tour.json and the tour pictures (made by tools/make_tour.py), src/PresetsGen.h for the factory sound list. Needs reportlab."""
import json, os, re, sys
from reportlab.lib import colors
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import mm
from reportlab.platypus import SimpleDocTemplate, Paragraph, Spacer, Table, TableStyle, Image, PageBreak, KeepTogether

_, txt_path, out = sys.argv[1:4]
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
tour = json.load(open(os.path.join(root, 'docs/tour/tour.json')))
sec = {}; cur = None
for line in open(txt_path, encoding='utf-8').read().splitlines():
    if line.startswith('# '): cur = line[2:].strip(); sec[cur] = []
    elif cur is not None: sec[cur].append(line)
para = lambda k: [p.strip() for p in '\n'.join(sec.get(k, [])).split('\n\n') if p.strip() and not p.strip().startswith('- ')]
bullets = lambda k: [l[2:].strip() for l in sec.get(k, []) if l.startswith('- ')]
presets = re.findall(r'\{ "([^"]+)", "([^"]+)", "([^"]*)", fp\d+', open(os.path.join(root, 'src/PresetsGen.h')).read())
install = [l for l in open(os.path.join(root, 'packaging/INSTALL.txt'), encoding='utf-8').read().splitlines()]

BG, PINK, LILAC, INK, DIM, TEAL = colors.HexColor('#0e0c14'), colors.HexColor('#ff1383'), colors.HexColor('#cd92fe'), colors.HexColor('#1d1a26'), colors.HexColor('#5b5870'), colors.HexColor('#0a9b7e')
st = lambda n, **k: ParagraphStyle(n, fontName=k.pop('font', 'Helvetica'), **k)
H1 = st('h1', fontSize=30, leading=34, textColor=PINK, font='Helvetica-Bold'); H2 = st('h2', fontSize=15, leading=19, textColor=colors.HexColor('#6a2bd0'), font='Helvetica-Bold', spaceBefore=10, spaceAfter=5)
B = st('b', fontSize=10, leading=14, textColor=INK); SM = st('s', fontSize=8.5, leading=11.5, textColor=DIM)
CELL = st('c', fontSize=8.6, leading=11.2, textColor=INK); CELLB = st('cb', fontSize=8.6, leading=11.2, textColor=PINK, font='Helvetica-Bold')
esc = lambda t: t.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')
story = [Paragraph('Pawphet-800', H1), Paragraph('Manual and interface tour . free and open source (AGPL-3.0-or-later) . github.com/SpeakingColors/Pawphet-800 . made by Studio 87', SM), Spacer(1, 8)]
for p in para('Intro'): story += [Paragraph(esc(p), B), Spacer(1, 5)]
story.append(Paragraph('Quick start', H2)); story += [Paragraph('&bull; ' + esc(t), B) for t in bullets('Quick start')]
story.append(Paragraph('Recommendations', H2)); story += [Paragraph('&bull; ' + esc(t), B) for t in bullets('Recommendations')]
story.append(PageBreak()); story.append(Paragraph('Install, remove and where your presets live', H2))
for l in install[2:]:
    story.append(Paragraph(esc(l).replace('  ', '&nbsp;&nbsp;') if l.strip() else '&nbsp;', B if not l.startswith(' ') else CELL))
story.append(PageBreak()); story.append(Paragraph('Interface tour', H2))
story.append(Paragraph('Pink numbers mark controls, teal letters mark displays. The tables on the next pages use the same numbers. These pictures come from the approved design the plugin window is built from.', SM)); story.append(Spacer(1, 4))
W = 180 * mm; story.append(Image(os.path.join(root, 'docs/tour/full.jpg'), W, W * tour['size'][1] / tour['size'][0]))
story.append(Spacer(1, 6)); story.append(Paragraph('Signal flow: two oscillators (A and B, each with up to 4 layers) -> Mixer with noise -> 24 dB ladder filter (Poly Mod and LFO can move pitch, pulse width and cutoff) -> amp envelope -> voice pool (Poly, Mono, Legato, Unison, Stack, Chord) -> volume -> smooth soft clip -> output meter.', B))
for pn in tour['panels']:
    if not pn['items']: continue
    story.append(PageBreak()); story.append(Paragraph(esc(pn['title']), H2))
    im = os.path.join(root, 'docs/tour/%s.jpg' % pn['key']); bw, bh = pn['box'][2], pn['box'][3]; w = min(170 * mm, 78 * mm * bw / bh); w = max(w, 24 * mm)
    story.append(Image(im, w, w * bh / bw)); story.append(Spacer(1, 6))
    rows = [[Paragraph('#', CELLB), Paragraph('Control', CELLB), Paragraph('Range', CELLB), Paragraph('Default', CELLB), Paragraph('What it does', CELLB)]]
    for it in pn['items']:
        rows.append([Paragraph(it['tag'], CELLB), Paragraph(esc(it['label']), CELLB), Paragraph(esc(it['rng']), CELL), Paragraph(esc(str(it['dflt'])), CELL), Paragraph(esc(it['tip']), CELL)])
    t = Table(rows, colWidths=[8 * mm, 26 * mm, 30 * mm, 18 * mm, 88 * mm], repeatRows=1)
    t.setStyle(TableStyle([('VALIGN', (0, 0), (-1, -1), 'TOP'), ('LINEBELOW', (0, 0), (-1, -1), .25, colors.HexColor('#d8d4e6')), ('TOPPADDING', (0, 0), (-1, -1), 2), ('BOTTOMPADDING', (0, 0), (-1, -1), 2)])); story.append(t)
story.append(PageBreak()); story.append(Paragraph('About and updates', H2)); story += [Paragraph('&bull; ' + esc(t), B) for t in bullets('About and updates')]
story.append(Paragraph('Under the hood', H2)); story += [Paragraph('&bull; ' + esc(t), B) for t in bullets('Under the hood')]
story.append(Paragraph('Factory sounds (bank A, %d)' % len(presets), H2))
cols = 3; per = -(-len(presets) // cols); rows = []
for i in range(per): rows.append([Paragraph('%03d  %s <font color="#0a9b7e">%s</font>' % (j + 1, esc(presets[j][0]), esc(presets[j][1])), CELL) if j < len(presets) else '' for j in [i + c * per for c in range(cols)]])
story.append(Table(rows, colWidths=[60 * mm] * 3))
def page(c, d):
    c.saveState(); c.setFont('Helvetica', 8); c.setFillColor(DIM); c.drawString(15 * mm, 8 * mm, 'Pawphet-800 . Studio 87 . free and open source'); c.drawRightString(195 * mm, 8 * mm, str(d.page)); c.restoreState()
SimpleDocTemplate(out, pagesize=A4, leftMargin=15 * mm, rightMargin=15 * mm, topMargin=14 * mm, bottomMargin=16 * mm, title='Pawphet-800 manual', author='Studio 87').build(story, onFirstPage=page, onLaterPages=page)
print('wrote', out)
