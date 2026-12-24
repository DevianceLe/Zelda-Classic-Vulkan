"""Writes src/port/zqeditor/zq_color_names_data.h: the color names that ZQuest 2.55 and 3.0 show in the tile
editor, from upstream's src/zq/colorname.cpp (GPL).

  python3 tools/zq_gen_color_names.py <upstream's src folder> src/port/zqeditor/zq_color_names_data.h

A name belongs to a color of 6 bits a channel, as upstream keeps them; of two names for one color the later
one counts, as there."""
import re, sys

src, out = sys.argv[1:3]
text = open(src + '/zq/colorname.cpp', encoding='utf-8', errors='replace').read()
names = {}
for h, name in re.findall(r'^\s*addname\(0x([0-9A-Fa-f]{6}), "([^"]*)"\);', text, re.M):
    v = int(h, 16)
    names[((v >> 16) // 4) << 16 | ((v >> 8 & 255) // 4) << 8 | (v & 255) // 4] = name
assert len(names) > 400
lines = ['// Made by tools/zq_gen_color_names.py from upstream\'s src/zq/colorname.cpp (ZQuest Classic, GPL).',
         '// 0xRRGGBB, each channel 0 to 63, in rising order.', '']
lines += ['    { 0x%06X, "%s" },' % (k, names[k]) for k in sorted(names)]
open(out, 'w', newline='\r\n').write('\n'.join(lines) + '\n')
print(len(names), 'names')
