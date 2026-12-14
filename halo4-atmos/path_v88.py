import struct
def read_path(raw):
 i=6
 i+=1+5*raw[i]
 i+=1+9*raw[i]
 assert raw[i] in (0,1), (raw.hex()[:120],i)
 if not raw[i]:return None
 if not raw[i+2]:return '2d'
 i+=3+raw[i+1]
 typ,att,sp=struct.unpack_from('<IIB',raw,i)
 if typ&3==1:return 'game'
 mode,loop,time,follow,n=struct.unpack_from('<IBiBI',raw,i+9)
 i+=23
 assert n<10000
 points=tuple(struct.iter_unpack('<fffi',raw[i:i+16*n]))
 i+=16*n
 k=struct.unpack_from('<I',raw,i)[0]
 i+=4
 assert k<1000 and i+16*k<=len(raw)
 return sp,mode,loop,time,follow,points,tuple(struct.iter_unpack('<II',raw[i:i+8*k])),tuple(struct.iter_unpack('<ff',raw[i+8*k:i+16*k]))
