import json,re,sys
G=json.load(open('melody-grids.json'))['grids']
G={g['id']:g for g in G if not g['id'].startswith('artist-') and 'steps_per_bar' not in g}
PC={'C':0,'D':2,'E':4,'F':5,'G':7,'A':9,'B':11}
def midi(n):
    m=re.match(r'^([A-G])([#b]?)(-?\d)$',n); p=PC[m.group(1)]+(1 if m.group(2)=='#' else -1 if m.group(2)=='b' else 0); return 12*(int(m.group(3))+1)+p
def pcof(s):
    p=PC[s[0]]
    if len(s)>1 and s[1]=='#':p+=1
    if len(s)>1 and s[1]=='b':p-=1
    return p%12
# category: (gate factor, max dur beats or None, base vel style)
CAT={'lead':(0.95,None),'pluck':(0.9,0.3),'arp':(0.55,None),'bass':(0.85,None),'brass':(0.95,None),'stab':(0.8,0.3),'keys':(0.9,None),'hoover':(0.92,None),'acid':(0.55,None)}
# (grid id, category, genre tag, display name)
LIST=[
 ('trance-anthem-fsm','lead','TRANCE','Trance Anthem'),('uplifting-climax-gm','lead','TRANCE','Uplifting Climax'),('cinematic-breakdown-gm','lead','TRANCE','Cinematic Breakdown'),('pop-trance-hook-fsm-136','lead','TRANCE','Pop Trance Hook'),
 ('happy-kit-lead-fsm','lead','HAPPY HC','Happy Anthem'),('stadium-hc-f','lead','HAPPY HC','Stadium Lead'),('happy-hardcore-singalong-am-170','lead','HAPPY HC','Singalong'),('silky-uk-hc-dm','lead','HAPPY HC','Silky UK Lead'),('glide-scream-fsm','lead','HAPPY HC','Glide Scream'),
 ('complextro-call-gphr-lead','lead','CYBERPUNK','Chiptune Call'),('dnb-anthem-lead-fm','lead','CYBERPUNK','DnB Anthem'),
 ('future-lead-cm','lead','','Future Lead'),('hands-up-332-hook-g-142','lead','','Hands Up 3-3-2'),('anime-edm-anthem-lead-dm','lead','','Anime Anthem'),('jpop-royal-road-anthem-c-190','lead','','J-Pop Anthem'),('euphoric-hs-fsm','lead','','Euphoric Hardstyle'),('stadium-anthem-kit-d-lead','lead','SYNTHWAVE','Stadium Lead D'),
 ('pedal-tone-am','pluck','TRANCE','Pedal Tone Pluck'),('jp-pluck-anthem-gm','pluck','TRANCE','Classic Pluck Anthem'),
 ('rave-piano-hook-c','keys','HAPPY HC','Rave Piano C'),('rave-piano-f','keys','HAPPY HC','Rave Piano F'),
 ('gate-arp-dm','arp','TRANCE','Gate Arp'),('melodic-techno-dm-arp','arp','','Melodic Techno Arp'),('anime-edm-spiccato-arp-dm','arp','','Spiccato Arp'),('neoclassical-arp-d-harmonic','arp','HAPPY HC','Hyper Arp'),
 ('cyberpunk-arp-e','arp','CYBERPUNK','Dark Arp'),('techno-dark-16th-arp-f-phrygian','arp','CYBERPUNK','Pedal Arp'),
 ('octave-bounce-bass-fsm','bass','TRANCE','Octave Bounce'),('offbeat-bass-hc-fsm','bass','HAPPY HC','Offbeat Bass'),('synthwave-dm-bass','bass','SYNTHWAVE','Outrun Bass'),('citypop-slap-bass-am-112','bass','SYNTHWAVE','City Pop Bass'),
 ('cyberpunk-reese-e','bass','CYBERPUNK','Reese Drone'),('funk-stab-bass-em','bass','CYBERPUNK','Funk Stab Bass'),('dnb-reese-fm','bass','','DnB Reese'),('speed-garage-rubber-bass-am','bass','','Rubber Bass'),('ukg-bassline-octave-warble-fm','bass','','Bassline Warble'),('melodic-techno-dm-sub','bass','','Rolling Sub'),('stadium-anthem-kit-d-bass','bass','','Syncopated Bass'),
 ('synthwave-dm-brass','brass','SYNTHWAVE','Outrun Brass'),('eurobeat-brass-riff-dm','brass','','Eurobeat Brass'),
 ('techno-rave-stab-f-phrygian','stab','CYBERPUNK','Rave Stab'),('rave-break-stab-am','stab','HAPPY HC','Break Stab'),('donk-offbeat-gm-170','stab','HAPPY HC','Donk'),('hard-house-donk-gm','stab','','Hard House Donk'),
 ('hard-house-hoover-gm','hoover','HAPPY HC','Hoover Call'),('stutter-hoover-f-phrygian','hoover','HAPPY HC','Stutter Hoover'),('halftime-hoover-gm','hoover','','Half-time Hoover'),
 ('gate-arp-dm','pluck','TRANCE','Trance Pluck Arp'),('trance-anthem-fsm','pluck','TRANCE','Trance Pluck Hook'),('happy-hardcore-singalong-am-170','pluck','HAPPY HC','Happy Pluck Hook'),('rave-piano-hook-c','pluck','HAPPY HC','Happy Pluck Bounce'),('future-lead-cm','pluck','SYNTHWAVE','Future Pluck'),('hands-up-332-hook-g-142','pluck','','Hands Up Pluck'),('anime-edm-spiccato-arp-dm','pluck','','Spiccato Pluck'),
 ('future-lead-cm','keys','SYNTHWAVE','Future Keys'),('hands-up-332-hook-g-142','keys','','Hands Up Keys'),('stadium-anthem-kit-d-lead','keys','','Stadium Keys'),
 ('acid-f-phrygian-132','acid','','Acid F'),('acid-warehouse-am-134','acid','','Warehouse Acid'),('acid-hard-fsharp-phrygian-148','acid','','Hard Acid'),('acid-trance-uplifter-dm-138','acid','TRANCE','Acid Trance'),
]
def chordnotes(c):
    c=c.strip(); bass=None
    if '/' in c: c,b=c.split('/'); bass=pcof(b)
    m=re.match(r'^([A-G][#b]?)(.*)$',c); root=pcof(m.group(1)); q=m.group(2)
    if q=='5': iv=[0,7,12]
    elif q.startswith('maj9'): iv=[0,4,7,11,14]
    elif q.startswith('maj7'): iv=[0,4,7,11]
    elif q.startswith('m9'): iv=[0,3,7,10,14]
    elif q.startswith('m7'): iv=[0,3,7,10]
    elif q.startswith('m'): iv=[0,3,7]
    elif q=='7#9': iv=[0,4,7,10,15]
    elif q=='13': iv=[0,4,7,10,21]
    elif q=='6': iv=[0,4,7,9]
    elif q=='7': iv=[0,4,7,10]
    elif q=='add9': iv=[0,4,7,14]
    elif q.startswith('sus4'): iv=[0,5,7]
    else: iv=[0,4,7]
    r=48+root  # C3..B3
    notes=[r+i for i in iv]
    if bass is not None:
        notes[0]=48+bass if bass<root or True else notes[0]
        if notes[0]>notes[1]: notes[0]-=12
    # keep the top inside A4 and spread: drop the fifth of 5-note chords
    if len(notes)>=5: notes.pop(2)
    return [n+12 if n<52 and i>0 else n for i,n in enumerate(notes)]
def chordsdemo(gid,genre,name):
    g=G[gid]; ev=[]
    for bi,c in enumerate(g['chords']):
        parts=c.split() if gid.startswith('citypop') else [c]
        L=4.0/len(parts)
        for pi,cc in enumerate(parts):
            for n in chordnotes(cc): ev.append([round(bi*4+pi*L,3),n,round(L-0.05,3),0.85])
    return dict(name=name,bpm=g['bpm'],len=len(g['chords'])*4,g=genre,k=f"{g['key']} {g['scale']}",ev=ev)
def grid(gid,cat,genre,name):
    g=G[gid]; gate,mx=CAT[cat]; ev=[]; nb=len(g['bars'])
    for bi,b in enumerate(g['bars']):
        t=b.split(); assert len(t)==16,(gid,bi,len(t))
        s=0
        while s<16:
            tok=t[s]
            if tok in('.','-'): s+=1; continue
            L=1
            while s+L<16 and t[s+L]=='-': L+=1
            d=L*0.25*gate
            if mx: d=min(d,mx)
            if cat=='lead' and s+L<16 and t[s+L] not in('.','-'): d=L*0.25-0.03
            if cat in('lead','brass','keys') and gid=='glide-scream-fsm': d=L*0.25+0.05  # overlap: legato scream
            vel=1.0 if s==0 else 0.92 if s%4==0 else 0.8 if s%2==0 else 0.7
            if cat=='bass': vel=0.95 if s%4==0 else 0.85
            if cat=='acid': vel=1.0 if s in(1,4,8,11,14) else 0.7
            ev.append([round(bi*4+s*0.25,3),midi(tok),round(d,3),round(vel,2)]); s+=L
    return dict(name=name,bpm=g['bpm'],len=nb*4,g=genre,k=f"{g['key']} {g['scale']}",ev=ev)
D={}
for gid,cat,genre,name in LIST: D.setdefault(cat,[]).append(grid(gid,cat,genre,name))
# chords (pads and strings): progressions from the grids
CH=[('trance-anthem-fsm','TRANCE','Trance Anthem Chords'),('uplifting-climax-gm','TRANCE','Uplifting Chords'),('pop-trance-hook-fsm-136','TRANCE','Pop Trance Chords'),
 ('synthwave-dm-brass','SYNTHWAVE','Outrun Chords'),('citypop-slap-bass-am-112','SYNTHWAVE','City Pop Chords'),('future-lead-cm','SYNTHWAVE','Future Chords'),
 ('cyberpunk-reese-e','CYBERPUNK','Power Drone'),('stadium-hc-f','HAPPY HC','Happy Chords'),('rave-piano-hook-c','HAPPY HC','Rave Chords'),
 ('pedal-tone-am','','Pedal Chords'),('silky-uk-hc-dm','','Silky Chords'),('hands-up-332-hook-g-142','','Hands Up Chords')]
D['chords']=[chordsdemo(a,b,c) for a,b,c in CH if len(G[a]['chords'])>=3 or a=='cyberpunk-reese-e']
# cyberpunk drone: one bar of E5 power chord x4 bars
cd=[x for x in D['chords'] if x['name']=='Power Drone'][0]; cd['len']=16; cd['ev']=[[bi*4,n,3.9,0.85] for bi in range(4) for n in chordnotes('E5')]
js='const DEMOS='+json.dumps(D,separators=(',',':'))+';\n'
open('demos.js','w').write(js)
print({k:len(v) for k,v in D.items()}, len(js)//1024,'KB')
