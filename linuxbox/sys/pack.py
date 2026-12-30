# the empty disk, without its empty parts: pack.py <disk.img> <home.pack>
import sys, struct
b = open(sys.argv[1], 'rb').read(); assert len(b) % (1 << 20) == 0
with open(sys.argv[2], 'wb') as o:
    o.write(b'HOME' + struct.pack('<I', len(b) >> 20))
    for i in range(0, len(b), 1024):
        if any(b[i:i + 1024]): o.write(struct.pack('<I', i // 1024) + b[i:i + 1024])
