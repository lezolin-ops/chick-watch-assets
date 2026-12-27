"""Append mirrored CHIK v3 pecks after export_alpha_assets.py. Run on macOS."""
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import zlib

fw = Path(__file__).resolve().parents[1]
pack = fw / 'assets_vec/chick_alpha_assets.bin'
header = fw / 'main/chick_vec/chick_assets_index.h'
report = fw / 'assets_vec/export_report.json'
meta = struct.Struct('<12H4I')
source = pack.read_bytes()
magic, version, count, pixels, max_rle, size, flags = struct.unpack_from('<4sHH4I', source)
assert (magic, version, count, size) in [(b'CHIK', 3, n, len(source)) for n in (11, 13)]
base = 24 + count * meta.size
clips = [list(meta.unpack_from(source, 24 + i * meta.size)) for i in range(count)]
end = clips[11][12] if count == 13 else size
body = bytearray(source[base:end])
delta = (13-count)*meta.size
seen = set()
for clip in clips[:11]:
    table = clip[13]
    if table not in seen:
        for i in range(clip[8]):
            off = table - base + i*12
            addr, = struct.unpack_from('<I', body, off)
            struct.pack_into('<I', body, off, addr + delta)
        seen.add(table)
    for field in (12, 13, 14):
        clip[field] += delta
assert clips[8][10] == 128
pal = clips[8][12] - base - delta
palette = body[pal:pal+384]
with tempfile.TemporaryDirectory() as tmp:
    exe = tmp + '/render_peck'
    subprocess.run(['clang', '-O2', '-framework', 'CoreGraphics',
                    str(fw/'tools/render_peck.c'), '-o', exe], check=True)
    frames = subprocess.check_output([exe], input=palette)

def encode(frame):
    out = bytearray()
    i = 0
    while i < len(frame):
        j = i+1
        while j < min(i+65,len(frame)) and frame[j] == frame[i]:
            j += 1
        if j-i >= 2:
            out.extend((0x80+j-i-2,frame[i]))
        else:
            while j < min(i+64,len(frame)) and (j+1 == len(frame) or frame[j] != frame[j+1]):
                j += 1
            out.append(0xc0+j-i-1)
            out.extend(frame[i:j])
        i = j
    return out

start = base + delta
pal_off = start + len(body)
body.extend(palette)
seg = start + len(body)
# Peck, look, scratch, preen, sleepy nod, flutter, turn, profile rest, shelter, blink. Both orientations share data.
lengths = [45,40,30,65,55,30,9,76,9,7]
segments = [[sum(lengths[:i]), length, False] for i,length in enumerate(lengths)]
n, area = sum(lengths), 204*208
assert len(frames) == area*n and area <= pixels
for first, length, loop in segments:
    body.extend(struct.pack('<HHB3x',first,length,loop))
table = start + len(body)
body.extend(bytes(n*12))
stored = {}
for i in range(n):
    frame = frames[i*area:(i+1)*area]
    if frame not in stored:
        raw = encode(frame)
        compressor = zlib.compressobj(9, zlib.DEFLATED, -15)
        data = compressor.compress(raw) + compressor.flush()
        stored[frame] = (start+len(body),len(data),len(raw),3)
        max_rle = max(max_rle,len(raw))
        body.extend(data)
    struct.pack_into('<IIHH',body,table-start+i*12,*stored[frame])
total = start+len(body)
clips = clips[:11]
qa = json.loads(report.read_text())
for mirror, name in enumerate(('peck_right','peck_left')):
    x = 4 if mirror else 40
    clips.append([11+mirror,mirror,248,279,x,56,204,208,n,40,128,len(segments),pal_off,table,seg,total-table-n*12])
    qa['clips'][name] = dict(frames=n,crop=[x,56,204,208],palette_count=128,
                             segments=segments,flash_bytes=0 if mirror else total-pal_off)
blob = struct.pack('<4sHH4I',magic,version,13,pixels,max_rle,total,flags)
blob += b''.join(meta.pack(*row) for row in clips) + body
assert len(blob) == total
qa['pack'].update(bytes=total,kb=round(total/1024,1),header_and_table_bytes=start,
                  max_rle_buf=max_rle,md5=hashlib.md5(blob).hexdigest())
h = header.read_text().replace('    CHICK_CLIP_COUNT = 11','    CHICK_CLIP_PECK_RIGHT = 11,\n    CHICK_CLIP_PECK_LEFT = 12,\n    CHICK_CLIP_COUNT = 13')
for key, value in [('CLIP_COUNT',13),('PACK_BYTES',total),('MAX_RLE_BUF',max_rle)]:
    h = re.sub(r'(#define CHICK_ASSET_'+key+r' +)\d+u',r'\g<1>'+str(value)+'u',h)
pack.write_bytes(blob)
header.write_text(h)
report.write_text(json.dumps(qa,indent=1,ensure_ascii=False)+'\n')
print(qa['pack'])
