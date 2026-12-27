import re,sys,collections,os
S=os.path.dirname(os.path.abspath(__file__))+'/'; sys.path.insert(0,S); import audit
R=collections.defaultdict(dict)
for f in('result0.txt','result1.txt'):
    for l in open(S+f):
        p=l.split()
        if len(p)>=4 and re.fullmatch('[0-9A-F]{4}',p[0]): R[int(p[0],16)][(p[1],int(p[2]))]=p[3:]
C={}
for op,r in R.items():
    lv=r[('live',-1)]
    for (k,h),v in r.items():
        if k=='live': continue
        if v[0]=='ok': c='ok'
        elif lv[0]=='fault' and lv[1]==v[1]:
            c='pointer' if k=='dead' and int(v[2],16)-int(lv[2],16)==0x123 else 'same'
        else: c='crash' if int(v[2],16)<0x2000 else 'other'
        C[(op,k,h)]=(c,v,lv)
