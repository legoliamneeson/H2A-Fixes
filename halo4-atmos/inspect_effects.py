"""Read-only inventory of Halo 4 Wwise v88 bank effects. No audio extraction."""
from pathlib import Path
import sys,struct,mmap,csv,collections
root=Path(sys.argv[1])/'halo4/sound/pc'
banks_by_id=collections.defaultdict(set)
objects=collections.defaultdict(set)
rows=set()
nodes=collections.defaultdict(set)
fx_slots=collections.defaultdict(set)
media=collections.defaultdict(set)
versions=collections.Counter()
events=collections.defaultdict(set)
plays=collections.defaultdict(set)
sources=collections.defaultdict(set)
def u(m,i):return struct.unpack_from('<I',m,i)[0]
for path in sorted(root.rglob('*.pck')):
    if not path.stat().st_size:continue
    with path.open('rb') as f,mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as b:
        if b[:4]!=b'AKPK' or not u(b,16):continue
        table=28+u(b,12)
        if table+4>len(b) or 4+20*u(b,table)>u(b,16):continue
        for j in range(u(b,table)):
            bank,block,size,pos,lang=struct.unpack_from('<5I',b,table+4+20*j)
            k=block*pos
            end=k+size
            if end>len(b) or b[k:k+4]!=b'BKHD':continue
            version=u(b,k+8)
            versions[version]+=1
            if version!=88:continue
            while k+8<=end:
                kind=b[k:k+4]
                stop=k+8+u(b,k+4)
                if stop>end:break
                if kind==b'HIRC':
                    i=k+12
                    for _ in range(u(b,k+8)):
                        if i+9>stop:raise ValueError(path)
                        t,n,key=struct.unpack_from('<BII',b,i)
                        if n<4 or i+5+n>stop:raise ValueError(path)
                        objects[t].add(key)
                        banks_by_id[key].add((str(path.relative_to(root)),bank))
                        if t==4 and n>=8 and n==8+4*u(b,i+9):
                            events[key].update(u(b,jj) for jj in range(i+13,i+5+n,4))
                        if t==3 and n>=10 and b[i+10]==4:plays[key].add(u(b,i+11))
                        if t in (18,19) and n>=8:
                            rows.add((str(path.relative_to(root)),bank,t,key,hex(u(b,i+9))))
                        if t in (2,5,6,7,9):
                            start=i+9
                            if t==2:
                                plugin=u(b,start)&15
                                media[u(b,start+8)].add(key)
                                sources[key].add(u(b,start+8))
                                start+=17 if u(b,start+4)==1 else 25
                                if plugin in (2,5):start+=4+u(b,start)
                            override,count=b[start:start+2]
                            parent=start+2+(1+7*count if count else 0)+4
                            if override>1 or count>4 or parent+4>i+5+n:raise ValueError((t,override,count))
                            slots=tuple((b[i_fx],u(b,i_fx+1),b[i_fx+5],b[i_fx+6]) for i_fx in range(start+3,start+3+7*count,7))
                            if any(slot>3 or shared>1 or rendered>1 for slot,fx,shared,rendered in slots):raise ValueError((key,slots))
                            if "position_reader" in globals():position_reader(key,b[parent:i+5+n])
                            fx_slots[key].add(slots)
                            nodes[key].add((t,u(b,parent),override,count))
                            if t!=2:rows.add((str(path.relative_to(root)),bank,t,key,f'override={override} effects={count}'))
                        i+=5+n
                k=stop
if __name__=='__main__':
    print('Banks',versions,'unique IDs',sorted((t,len(v)) for t,v in objects.items()))
    for t in [7,18,19]:print(t,collections.Counter(r[-1] for r in rows if r[2]==t).most_common(12))
    with open('effect_inventory.csv','w',newline='') as f:
        w=csv.writer(f);w.writerow(['package','bank','type','id','plugin_or_slots']);w.writerows(sorted(rows))
    if len(sys.argv)>2:
        matches=set()
        with open(sys.argv[2]) as f:
            for row in csv.DictReader(f):
                if not row['candidate_media'].isdigit():continue
                for sound in media[int(row['candidate_media'])]:
                    node=sound
                    seen=set()
                    while node and node not in seen and len(nodes[node])==1:
                        seen.add(node)
                        kind,parent,override,count=next(iter(nodes[node]))
                        if kind==7 or override or not parent:
                            matches.add((row['event'],row['candidate_media'],sound,node,kind,override,count))
                            break
                        node=parent
        with open('capture_routes.csv','w',newline='') as f:
            w=csv.writer(f);w.writerow(['event','media','sound','first_actor_or_override','type','override','effects']);w.writerows(sorted(matches))
        print('Candidates',len(matches),'events',len({r[0] for r in matches}),'actor mixers',len({r[3] for r in matches if r[4]==7}),'override empty',len({r[3] for r in matches if r[5:] == (1,0)}))
