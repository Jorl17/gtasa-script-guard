import sys,struct,audit
src,dst=sys.argv[1:]; b=bytearray(open(src,'rb').read()); ins,bad=audit.decode(bytes(b)); assert not bad
at=0x1340; task,rnd=ins[at],ins[ins[at][3]]; back=rnd[3]; assert task[0]==0x792 and rnd[0]==0x209
i=back
while ins[i][0]!=0x4EF: i=ins[i][3]
skip=i; ped=bytes(b[at+2:at+5]); lab=lambda o:b'\x01'+struct.pack('<i',-o); new=len(b)
code=b'\xd6\x00\x04\x00'+b'\x6d\x05'+ped+b'\x4d\x00'+lab(skip)+bytes(b[at:back])+b'\x02\x00'+lab(back)
b[at:back]=(b'\x02\x00'+lab(new)).ljust(back-at,b'\0'); open(dst,'wb').write(b+code)
n,bad=audit.decode(bytes(b+code)); assert not bad
for k in list(range(0x1329,0x1330))+[at]+sorted(x for x in n if x>=new)+[skip]:
    if k in n: print(hex(k),audit.O[n[k][0]][0],n[k][2])
print('other commands unchanged:',all(n.get(k)==v for k,v in ins.items() if not at<=k<back), len(ins),len(n))
_,_,f=audit.run(dst); print('unchecked left:',[(hex(k),audit.O[v[0]][0]) for k,v in f.items()])
