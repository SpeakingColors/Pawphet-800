# Copy reference/engine.js into the mockup's engine block (the mockup runs exactly this file).
import re,sys
root=__file__.rsplit('/tools/',1)[0]
p=root+'/mockup/Pawphet-800_mockup.html'; s=open(p).read(); e=open(root+'/reference/engine.js').read()
a=s.index('<script type="text/plain" id="engineSrc">')+len('<script type="text/plain" id="engineSrc">'); b=s.index('</script>',a)
s=s[:a]+e.rstrip('\n')+'\n'+s[b:]
open(p,'w').write(s); print('engine synced')
