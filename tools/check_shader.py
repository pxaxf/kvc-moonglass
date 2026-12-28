# Checks a PICA shader for the things that freeze a real console but not an emulator:
# every component of every output written exactly once, no two mova in a row, no output left out, instruction count.
import re,sys
bad=0
for f in sys.argv[1:]:
    outs={}; prev=''; n=0
    for l in open(f):
        l=l.split(';')[0].strip()
        if not l: continue
        m=re.match(r'\.out (\w+) (\w+)(?:\.(\w+))?$',l)
        if m: outs[m[1]]={c:0 for c in (m[3] or 'xyzw')}; continue
        if l[0]=='.' or l.endswith(':'): continue
        n+=1; op,_,a=l.partition(' '); d=a.split(',')[0].strip(); r,_,c=d.partition('.')
        if op=='mova' and prev=='mova': print(f,'two mova in a row'); bad=1
        prev=op
        if r in outs:
            for x in dict.fromkeys(c or 'xyzw'): outs[r][x]=outs[r].get(x,0)+1
    for o,c in outs.items():
        for x,k in c.items():
            if k!=1: print(f'{f}: {o}.{x} written {k} times'); bad=1
    print(f,n,'instructions,','BAD' if bad else 'ok')
sys.exit(bad)
