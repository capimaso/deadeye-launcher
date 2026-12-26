# Prepara a Special Elite para o app: python tools/make_font.py SpecialElite-Regular.ttf fonts/SpecialElite-Regular.ttf 0.93
# O original e do Google Fonts (google/fonts, pasta apache/specialelite). So a altura declarada muda: o GDI corta o que passa dela, e os acentos das
# maiusculas (o til de "SESSAO") sumiam. As letras ficam iguais.
import struct, sys
b = bytearray(open(sys.argv[1], "rb").read()); k = float(sys.argv[3]); n = struct.unpack(">H", b[4:6])[0]; t = {}
for i in range(n): o = 12 + 16 * i; t[bytes(b[o:o+4])] = (o, *struct.unpack(">II", b[o+8:o+16]))
em = struct.unpack(">H", b[t[b"head"][1]+18:t[b"head"][1]+20])[0]; a = int(em * k)
h, w = t[b"hhea"][1], t[b"OS/2"][1]; print("em", em, "hhea", struct.unpack(">hh", b[h+4:h+8]), "win", struct.unpack(">HH", b[w+74:w+78]), "->", a)
b[h+4:h+6] = struct.pack(">h", a); b[w+68:w+70] = struct.pack(">h", a); b[w+74:w+76] = struct.pack(">H", a)
s = lambda x: sum(struct.unpack(f">{(len(x)+3)//4}I", bytes(x) + b"\0" * (-len(x) % 4))) & 0xFFFFFFFF
hd = t[b"head"][1]; b[hd+8:hd+12] = b"\0" * 4
for o, off, ln in t.values(): b[o+4:o+8] = struct.pack(">I", s(b[off:off+ln]))
b[hd+8:hd+12] = struct.pack(">I", (0xB1B0AFBA - s(b)) & 0xFFFFFFFF); open(sys.argv[2], "wb").write(b)
