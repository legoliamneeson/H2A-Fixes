import pefile, struct, sys
pe = pefile.PE(sys.argv[1]); out = open(sys.argv[2], 'wb')
def hdr(size, typ, name, lang, flags):
    h = struct.pack('<II', size, 32) + struct.pack('<HH', 0xFFFF, typ) + struct.pack('<HH', 0xFFFF, name)
    h += struct.pack('<IHHII', 0, flags, lang, 0, 0)
    return h
out.write(hdr(0, 0, 0, 0, 0))
n = 0
for t in pe.DIRECTORY_ENTRY_RESOURCE.entries:
    for nm in t.directory.entries:
        for l in nm.directory.entries:
            d = l.data.struct
            raw = pe.get_data(d.OffsetToData, d.Size)
            flags = 0x1030 if t.id in (3, 14, 16) else 0x1030
            out.write(hdr(len(raw), t.id, nm.id, l.id, flags) + raw)
            out.write(b'\0' * ((4 - len(raw) % 4) % 4)); n += 1
print('wrote', n, 'resources')
