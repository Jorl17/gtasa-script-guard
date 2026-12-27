"""Compare the results of the probe without and with Script Guard. Usage: verify.py <folder with before0.txt, before1.txt, after0.txt and after1.txt>"""
import re,collections,os,sys
HERE=os.path.dirname(os.path.abspath(__file__)); S=os.path.join(sys.argv[1],''); sys.path.insert(0,HERE); import audit
def load(w):
    r={}
    for n in '01':
        for l in open(S+w+n+'.txt'):
            p=l.split()
            if len(p)>4 and re.fullmatch('[0-9A-F]{4}',p[0]): r[int(p[0],16),p[1],int(p[2])]=p[3:]
    return r
b,a=load('before'),load('after'); G={}
for l in open(os.path.join(HERE,'..','commands.h')):
    m=re.match(r'    \{0x(....), \d+, (\d), \d, \{(.*?\})\},',l)
    if m:
        for i,n in re.findall(r'\{(\d+), \w+, (\d)',m[3]): G[int(m[1],16),int(i)]=(int(n),int(m[2]))
print('tests',len(b),len(a)); c=collections.Counter(); bad=[]
for k,v in b.items():
    op,kind,h=k; w=a.get(k,['missing']); g=G.get((op,h))
    if g and (kind=='dead' or kind=='none' and g[0]):
        i=w[1].split('/') if w[0]=='ok' else None; good=i and i[0]==i[1] and (not g[1] or w[2]=='0'); c['skipped correctly' if good else 'NOT skipped']+=1
    else:
        good=v==w or (v[0]=='fault'==w[0] and v[1]==w[1]); c['unchanged' if good else 'CHANGED']+=1
    if not good: bad.append((hex(op),kind,h,v,w))
print(dict(c)); print(bad[:25])
print('still crash with a missing handle:',[(hex(o),h,audit.O[o][0]) for (o,k,h),v in a.items() if k=='dead' and v[0]=='fault' and b[o,'live',-1][1]!=v[1]])
