from pathlib import Path
import re,sys,csv,collections
root=Path(sys.argv[1])
names={}
def fnv(s):
 h=2166136261
 for c in s.lower():h=((h*16777619)^c)&0xffffffff
 return h
for p in (root/'halo4/maps').glob('*.map'):
 with p.open('rb') as f:
  data=f.read(8*1024*1024)
 for name in re.findall(rb'(?i)(?:play|stop|start|loop|end)_[a-z0-9_]{3,155}(?=\x00)',data):
  names.setdefault(name.lower(),p.name)
with open('map_audio_events.csv','w',newline='') as f:
 w=csv.writer(f)
 for name,origin in names.items():w.writerow((fnv(name),name.decode(),origin))
print(len(names))
