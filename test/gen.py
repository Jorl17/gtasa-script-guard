# Writes one test per command that takes a character, car or object: all alive, one missing, one set to -1.
import sys,struct; sys.path.insert(0,__file__.rsplit('\\',1)[0].rsplit('/',1)[0]); import audit
K={'Char':0,'Car':1,'Object':2}; LIVE,DEAD=0x0001,0x0024
def enc(t,v): 
    return b'\x01'+struct.pack('<i',v)
def arg(t,kind):
    if t in K: return enc(t,{'live':1,'dead':0x124,'none':-1}[kind])
    if t=='float': return b'\x06'+struct.pack('<f',1.0)
    if t in('string','gxt_key','text_label','zone_key'): return b'\x09TESTTST\0'
    if t and t.startswith('model'): return b'\x04\x00'
    return b'\x04\x01'
rows=[]
for op,(name,n,va,ti,to,ext,at) in sorted(audit.O.items()):
    hs=[i for i,t in enumerate(ti) if t in K]
    if not hs or va or n<0 or ext not in('default','CLEO+','NewOpcodes'): continue
    if op in(0x056D,0x056E,0x03CA,0x0118,0x0119): continue
    if len(ti)+len(to)!=n: print('count',hex(op),name,n,len(ti),len(to),file=sys.stderr)
    tests=[('live',-1)]+[('dead',h) for h in hs]+[('none',h) for h in hs]
    for kind,h in tests:
        b=struct.pack('<H',op)
        for i,t in enumerate(ti): b+=arg(t,kind if i==h else 'live')
        for i,t in enumerate(to): b+=b'\x03'+struct.pack('<H',i)
        rows.append('%04X %d %s %d %s'%(op,{'default':0,'CLEO+':1,'NewOpcodes':2}[ext],kind,h,b.hex()))
open(sys.argv[1],'w').write('\n'.join(rows)+'\n'); print(len(rows),'tests')
