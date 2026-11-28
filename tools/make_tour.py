#!/usr/bin/env python3
"""Shoots the interface tour for the manual: a full window picture with numbered badges on every control (pink) and lettered
badges on every display (teal), plus one crop per panel and docs/tour/tour.json (control names, ranges, defaults, info-bubble text).
The picture comes from the approved mockup (same artwork and positions the plugin editor is built from).
Run: python3 tools/make_tour.py mockup/Pawphet-800_mockup.html docs/tour"""
import asyncio, json, os, re, sys
from PIL import Image, ImageDraw, ImageFont
from playwright.async_api import async_playwright

S = 2; PX = 70
PANELS = [  # key, title, x, y, w, h (panel space), plain text about what it does
 ('header', 'Header and presets', 0, 0, 1460, 92), ('polymod', 'Poly Mod, destination and voice mode', 14, 104, 180, 262), ('lfo', 'LFO', 204, 104, 180, 262),
 ('perform', 'Perform: program, glide, stack, arp', 14, 386, 370, 300), ('scope', 'Oscillator screen and polyphony', 396, 100, 624, 270), ('osca', 'Oscillator A', 396, 386, 236, 300),
 ('oscb', 'Oscillator B', 642, 386, 236, 300), ('mixer', 'Mixer', 888, 386, 132, 300), ('filter', 'Filter', 1032, 100, 334, 270), ('envs', 'Envelopes', 1032, 386, 334, 300), ('out', 'Output', 1376, 104, 72, 582)]
EXTRA = [  # label, kind, x, y (panel space, badge anchor), text
 ('Preset bar', 'k', 562, 38, 'Shows bank, program number, name and category. Click to open the browser: banks A to G, recent sounds, search and category filter. The arrows step to the previous or next sound.'),
 ('ECO 2x / HQ 4x', 'k', 974, 22, 'Oversampling. ECO 2x is light on the CPU, HQ 4x gives the cleanest top end.'),
 ('Settings', 'k', 1117, 39, 'Master tune, velocity sensitivity, tempo for the standalone app, hover help, About and support. Nothing is sent anywhere.'),
 ('SAVE', 'k', 1205, 39, 'Save the current sound into a user bank (B to G; 999 slots in total over the 7 banks). Asks before overwriting.'),
 ('Voice mode', 'k', 24, 313, 'POLY, MONO, LEGATO, UNISON, STACK or CHORD. Stack gives every note its own stack of detuned voices; Chord plays a captured chord from every key.'),
 ('Stack 2x 4x 8x 16x', 'k', 178, 351, 'Quick setting for the Voices knob (and the layers inside each voice). Switches to Stack when pressed.'),
 ('LFO shape', 'k', 293, 213, 'Sine, triangle, saw, ramp, square or random.'),
 ('LFO mode', 'k', 379, 332, 'FREE runs in Hz, SYNC follows the tempo, RETRIG restarts the LFO with every note.'),
 ('Program display', 'k', 34, 414, 'Tap the top half for the next sound, the bottom half for the previous one.'),
 ('Keypad', 'k', 370, 401, 'Type a 3-digit program number. BANK switches A to G. REC saves the current sound to the typed number in a user bank.'),
 ('Arp settings', 'k', 20, 664, 'Click the words to cycle mode (up, down, up and down, random), rate (1/4 to 1/32), octaves (1 to 3) and gate (25 to 100 percent).'),
 ('Polyphony', 'k', 708, 148, 'How many voices can sound at once: 8, 16, 32, 64, 128 or 256. A stack of 8 uses 8 voices per note.'),
 ('Scope', 'd', 406, 110, 'Live output locked to the note so it stands still, the played pitch, and a row of voice lights with the voice count.'),
 ('Filter curve', 'd', 1048, 116, 'The real 24 dB per octave ladder response. Yellow dashed line: cutoff. Drag sideways for cutoff, up and down for resonance.'),
 ('Envelope screen', 'd', 1042, 396, 'Pick FILTER ENV (amber) or AMP ENV (lavender) in the top right, then drag the dots: attack peak, decay and sustain point, release end.'),
 ('Output meter', 'd', 1428, 128, 'Left and right peak meter in dB with peak hold. The pink lights show clipping; click to reset them and the max readout.')]

def rect_of(x, y):
    for k, t, px, py, w, h in PANELS[::-1] if False else PANELS:
        if k == 'header': continue
        if px <= x < px + w and py <= y < py + h: return k
    return 'header' if y < 100 else None

async def main(mock, out):
    os.makedirs(out, exist_ok=True)
    async with async_playwright() as p:
        b = await p.chromium.launch(executable_path='/usr/bin/google-chrome')
        pg = await b.new_page(viewport={'width': 1600, 'height': 1000}, device_scale_factor=S)
        await pg.goto('file://' + os.path.abspath(mock)); await pg.wait_for_timeout(900)
        await pg.add_style_tag(content='#toast{display:none!important}')
        data = await pg.evaluate('''()=>{const f=(id,v)=>{try{return __EXP.PD[id][3](v)}catch(e){return String(v)}};
          return window.LAYOUT.map(x=>{const o={...x};if(x.t==='k'){const d=__EXP.PD[x.id];o.mn=d[0];o.mx=d[1];o.def=INIT[x.id];o.fmin=f(x.id,d[0]);o.fmax=f(x.id,d[1]);o.fdef=f(x.id,INIT[x.id]);o.tip=d[4].replace(/<[^>]+>/g,'');}
            else{o.tip=(x.tip||'').replace(/<[^>]+>/g,'');if(x.id)o.def=INIT[x.id];}return o;})}''')
        await pg.wait_for_timeout(300)
        await pg.locator('#synth').screenshot(path=out + '/raw.png')
        await b.close()
    items = []  # every numbered control
    for d in data:
        x, y = d['x'], (d['y'] if d['t'] == 'k' else d['y'] + 8)
        items.append(dict(kind='k', label=d['label'], x=x, y=y, tip=re.sub(r'\s+', ' ', d['tip']).strip(),
            rng=('%s to %s' % (d['fmin'], d['fmax'])) if d['t'] == 'k' else 'on or off', dflt=(d['fdef'] if d['t'] == 'k' else ('on' if d.get('def') else 'off')) if d['t'] == 'k' or d.get('id') else 'off'))
    for l, kind, x, y, t in EXTRA: items.append(dict(kind=kind, label=l, x=x, y=y, tip=t, rng='', dflt=''))
    im = Image.open(out + '/raw.png').convert('RGB'); dr = ImageDraw.Draw(im)
    font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', 17)
    n = 0; L = 0; panels = {k: dict(key=k, title=t, box=[x, y, w, h], items=[]) for k, t, x, y, w, h in PANELS}
    # number controls first (reading order top to bottom by panel), then displays with letters
    order = {k: i for i, (k, *_r) in enumerate(PANELS)}
    items.sort(key=lambda i: (order.get(rect_of(i['x'], i['y']) or 'out', 99), i['y'] // 40, i['x']))
    for it in items:
        k = rect_of(it['x'], it['y']) or 'header'
        if it['kind'] == 'd': L += 1; it['tag'] = chr(64 + L)
        else: n += 1; it['tag'] = str(n)
        cx, cy = (it['x'] + PX) * S, it['y'] * S; r = 13
        col = (2, 235, 186) if it['kind'] == 'd' else (255, 19, 131)
        dr.ellipse([cx - r, cy - r, cx + r, cy + r], fill=col, outline=(10, 8, 14), width=2)
        dr.text((cx, cy), it['tag'], fill=(10, 8, 14) if it['kind'] == 'd' else (255, 255, 255), font=font, anchor='mm')
        panels[k]['items'].append(it)
    im.save(out + '/full.jpg', quality=88); os.remove(out + '/raw.png')
    json.dump(dict(panels=list(panels.values()), size=im.size), open(out + '/tour.json', 'w'), indent=1)
    for k, t, x, y, w, h in PANELS:
        im.crop(((x + PX) * S, y * S, (x + PX + w) * S, (y + h) * S)).save(out + '/%s.jpg' % k, quality=90)
    print(n, 'numbered controls,', L, 'displays')
asyncio.run(main(sys.argv[1], sys.argv[2]))
