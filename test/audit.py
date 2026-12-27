# For every script: which commands use a character, car or object that no check covers since the last wait.
import sys,json,struct,os,collections
S=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
L=json.load(open(S+'/salib.json',encoding='utf-8')); O={}
for e in L['extensions']:
    if e['name'] in('SAMPFUNCS','imgui'): continue
    for c in e['commands']:
        k=int(c['id'],16)
        if k not in O: O[k]=(c['name'],c.get('num_params',0),any(p.get('type')=='arguments' for p in c.get('input',[])+c.get('output',[])),[p.get('type') for p in c.get('input',[])],[p.get('type') for p in c.get('output',[])],e['name'],c.get('attrs',{}))
H={'Char':'char','Car':'car','Object':'object'}
CHECK={0x056D:('char',1),0x0118:('char',0),0x02E0:None,0x056E:('car',1),0x0119:('car',0),0x03CA:('object',1)}
def par(b,i):
    t=b[i]; i+=1
    if t==0: return (0,None),i
    if t==1: return (1,struct.unpack_from('<i',b,i)[0]),i+4
    if t in(2,3): return (t,struct.unpack_from('<H',b,i)[0]),i+2
    if t==4: return (4,struct.unpack_from('<b',b,i)[0]),i+1
    if t==5: return (5,struct.unpack_from('<h',b,i)[0]),i+2
    if t==6: return (6,struct.unpack_from('<f',b,i)[0]),i+4
    if t in(7,8,12,13,18,19): return (t,struct.unpack_from('<HHBB',b,i)[:2]),i+6
    if t==9: return (9,b[i:i+8]),i+8
    if t==14: n=b[i]; return (14,b[i+1:i+1+n]),i+1+n
    if t==15: return (15,b[i:i+16]),i+16
    if t in(10,11,16,17): return (t,struct.unpack_from('<H',b,i)[0]),i+2
    raise ValueError
def decode(b):
    ins={}; todo=[0]; bad=0; tgt=set()
    while todo:
        i=todo.pop()
        while 0<=i<len(b)-1 and i not in ins:
            s=i; op=struct.unpack_from('<H',b,i)[0]; i+=2; neg=op>>15; op&=0x7fff
            if op not in O: bad+=1; break
            n,c,va,_,_,_,_=O[op]; a=[]
            try:
                if va or c<0:
                    while True:
                        p,i=par(b,i)
                        if p[0]==0: break
                        a.append(p)
                else:
                    for _ in range(c): p,i=par(b,i); a.append(p)
            except Exception: bad+=1; break
            ins[s]=(op,neg,a,i)
            lab=[ -p[1] for p in a if p[0]==1 and p[1]<0 and -p[1]<len(b)]
            if op in(0x0002,0x004D,0x0050,0x0871,0x0872,0x0AB1): todo+=lab
            if op in(0x0002,0x0051,0x004E,0x0A93,0x0AB2,0x05): 
                if op!=0x05: break
    return ins,bad
def run(path):
    b=open(path,'rb').read(); ins,bad=decode(b)
    # Subroutines that contain a wait, directly or through another call.
    def reach(t):
        seen=set(); q=[t]; w=False; calls=set()
        while q:
            i=q.pop()
            if i in seen or i not in ins: continue
            seen.add(i); op,neg,a,nx=ins[i]
            if op==1: w=True
            if op in(0x50,0x0AB1): calls.add(-a[0][1])
            if op in(0x51,0x4E,0x0A93,0x0AB2): continue
            if op in(2,0x4D) and a[0][0]==1: q.append(-a[0][1])
            if op in(0x0871,0x0872): q+=[-p[1] for p in a if p[0]==1 and p[1]<0]
            if op!=2: q.append(nx)
        return w,calls,seen
    subs={-a[0][1] for op,n,a,x in ins.values() if op in(0x50,0x0AB1) and a and a[0][0]==1}
    R={t:reach(t) for t in subs}; W={t for t in subs if R[t][0]}
    while True:
        n={t for t in subs if t in W or R[t][1]&W}
        if n==W: break
        W=n
    key=lambda p: p if p[0] in(2,3) else (p[0],p[1]) if p[0] in(7,8,12,13) else None
    # Must-analysis. State: frozenset of variables known to hold a live entity, plus the open condition block.
    st={0:(frozenset(),None)}; q=[0]; finds={}
    def push(i,s):
        o=st.get(i)
        n=s if o is None else (o[0]&s[0], s[1] if o[1]==s[1] else None)
        if o!=n: st[i]=n; q.append(i)
    while q:
        i=q.pop()
        if i not in ins: continue
        live,cond=st[i]; op,neg,a,nx=ins[i]; live=set(live)
        name,c,va,ti,to,ext,attrs=O[op]; iscond=attrs.get('is_condition')
        if op==0x00D6: push(nx,(frozenset(live),(a[0][1],()))); continue
        if op==0x4D:
            t=set(live); f=set(live)
            if cond:
                n,facts=cond
                for v,true in facts:
                    if n<8:
                        if true: t.add(v)
                        elif n==0: f.add(v)
                    elif not true: f.add(v)
                    elif n>=21 and len(facts)==n-19 and len({x for x,y in facts if y})==1: t.add(v)
            push(nx,(frozenset(t),None)); push(-a[0][1],(frozenset(f),None)); continue
        if op==1: push(nx,(frozenset(),None)); continue
        if op==2: push(-a[0][1],(frozenset(live),None)); continue
        if op in(0x50,0x0AB1) and a[0][0]==1:
            t=-a[0][1]
            push(t,(frozenset(live) if op==0x50 else frozenset(),None))
            push(nx,(frozenset() if t in W else frozenset(live),None)); continue
        if op in(0x51,0x4E,0x0A93,0x0AB2): continue
        new=None
        if op in CHECK and CHECK[op]:
            kind,pos=CHECK[op]; k=key(a[0])
            if k: new=(k, bool(pos)!=bool(neg))
        else:
            for t,p in zip(ti,a):
                k=key(p)
                if t in H and k:
                    if k not in live: finds[i]=(op,H[t],k,ext); 
                    live.add(k)
            outs=a[len(ti):]
            for t,p in zip(to,outs):
                k=key(p)
                if not k: continue
                live.discard(k)
                if t in H:
                    if iscond: new=(k,not neg)
                    else: live.add(k)
            if op in(0x84,0x85,0x86,0x87,0x88,0x89) and len(a)==2 and key(a[0]):
                (live.add if key(a[1]) in live else live.discard)(key(a[0]))
            elif op in(4,5,6,7): live.discard(key(a[0]))
        if new and cond: cond=(cond[0],cond[1]+(new,))
        push(nx,(frozenset(live),cond))
    # The player always exists.
    return ins,bad,{i:f for i,f in finds.items() if f[2] not in((2,12),(2,3))}
if __name__=='__main__':
    tot=collections.Counter(); files=0; nf=0; ops=collections.defaultdict(set)
    for d in sys.argv[1:]:
        for r,_,fs in os.walk(d):
            for f in sorted(fs):
                if f.lower().endswith(('.cs','.qa','.cm')):
                    ins,bad,fi=run(os.path.join(r,f)); nf+=1; files+=bool(fi)
                    print('%-34s %5d commands, %d unreadable, %d unchecked'%(f,len(ins),bad,len(fi)))
                    for i,(op,k,v,e) in fi.items(): tot[(op,e)]+=1; ops[op].add(f)
    print('scripts',nf,'with unchecked uses',files,'uses',sum(tot.values()),'different commands',len(tot))
    for (op,e),n in tot.most_common(): print('%04X %-50s %-10s %4d uses in %d scripts'%(op,O[op][0],e,n,len(ops[op])))
