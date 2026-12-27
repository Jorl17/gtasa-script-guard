from classify import *
K={'Char':'PED','Car':'CAR','Object':'OBJECT'}
rows=[]; dropped=[]
for op in sorted(R):
    name,n,va,ti,to,ext,at=audit.O[op]; hs=[]
    for i,t in enumerate(ti):
        if t not in K: continue
        d=C[(op,'dead',i)]; m=C[(op,'none',i)]
        main=i==0 and d[0]=='same'
        if d[0]!='crash' and not main: continue
        if any(x in('string','gxt_key','text_label','zone_key') for x in ti[ti.index(next(z for z in ti if z in K)):i]): dropped.append((hex(op),name)); continue
        minus=m[0]=='crash' or (m[0]=='same' and ext=='CLEO+')
        hs.append('{%d, %s, %d}'%(i,K[t],minus))
    if hs: rows.append('    {0x%04X, %d, %d, %d, {%s}, "%s"},'%(op,n,bool(at.get('is_condition')),len(hs),', '.join(hs[:3]),name)); assert len(hs)<=3,(hex(op),hs)
print('/* Commands of the game and CLEO+ that crash when a ped, car or object no longer exists, measured with test/probe.c:\n * opcode, number of parameters, is a condition, number of entities to check, {parameter, kind, -1 crashes too}, name. */')
print('static const Command COMMANDS[] = {'); print('\n'.join(rows)); print('};')
print(len(rows),'commands, dropped',dropped,file=sys.stderr)
