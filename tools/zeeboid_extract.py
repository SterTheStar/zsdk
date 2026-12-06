#!/usr/bin/env python3
"""Extrai as pecas dos Zeeboids do app Zeeboids (Zeebo, mod 279382) para os
formatos compactos que zsdk::zeeboid::PartLibrary le em tempo de execucao
(ver docs/13_zeeboids.md).

Os modelos e texturas sao da Tectoy Digital e NAO vao para nenhum repositorio
nem pacote: cada um gera os seus a partir da propria copia do Zeeboids.

    python tools/zeeboid_extract.py <Zeeboids.zip | resources.pakz> [saida]

Saida padrao: ./zeeboid/. Copie a pasta para o diretorio do app (o mesmo
caminho passado a PartLibrary::Load). So usa a biblioteca padrao do Python.

Formatos de entrada (engenharia reversa):
- resources.pakz: "PACK", u32 offset do indice, u32 ?; cada arquivo e um stream
  LZMA "alone"; indice de entradas de 64 bytes (nome[56], u32 offset, u32 tamanho).
- .m3g: M3G (JSR184) da "Crazyball Engine" com pequenas diferencas: secao do
  header com tamanhos fora do padrao, um byte extra no fim de Node, e o objeto 27
  (indices de triangulos, u8 ou u16).
- .atitc: cabecalho de 24 bytes (0xCCC40002, w, h, niveis de mipmap, formato
  0x65 = ATC RGB / 0x66 = ATC RGBA alfa interpolado, tamanho dos dados).

Formatos de saida (little-endian, tudo alinhado em 4 bytes):
- .zgm (lista de malhas estaticas):
    "ZGM1" u16 count u16 0 | u32 offset[count]
    malha: u16 nv u16 ni | f32 pos_scale, pos_bias[3], uv_scale, uv_bias[2]
           | i16 pos[nv*3] (pad 4) | i16 uv[nv*2] | u16 idx[ni] (pad 4)
- .zga (corpo com animacoes por frames de malha):
    "ZGA1" u16 nv u16 ni u16 nanims u16 0 | f32 uv_scale, uv_bias[2]
    | i16 uv[nv*2] | u16 idx[ni] (pad 4) | u32 anim_offset[nanims]
    anim: u16 nframes u16 frame_ms | por frame: f32 pos_scale, pos_bias[3],
          head_pos[3], head_quat[4] (x, y, z, w) | i16 pos[nv*3] (pad 4)
- .ztx (textura ATC, so o nivel 0, recortada ao retangulo com alfa):
    "ZTX1" u16 full_w u16 full_h u16 x0 u16 y0 u16 w u16 h u8 fmt (0 RGB, 1 RGBA) u8[3]
    | blocos 4x4 (8 ou 16 bytes) em ordem de linha
"""

import io
import lzma
import os
import struct
import sys
import zipfile
import zlib

# ---------------------------------------------------------------------------
# resources.pakz
# ---------------------------------------------------------------------------

def read_pakz(data):
    """Devolve {nome: bytes} de um resources.pakz."""
    if data[:4] != b"PACK":
        raise ValueError("nao e um resources.pakz")
    toc = struct.unpack_from("<I", data, 4)[0]
    files = {}
    for i in range((len(data) - toc) // 64):
        e = data[toc + i * 64: toc + i * 64 + 64]
        name = e[:56].split(b"\0")[0].decode("latin1").replace("\\", "/")
        off, size = struct.unpack_from("<II", e, 56)
        files[name] = lzma.LZMADecompressor(format=lzma.FORMAT_ALONE).decompress(data[off:off + size])
    return files


def load_input(path):
    if path.lower().endswith(".zip"):
        with zipfile.ZipFile(path) as z:
            names = [n for n in z.namelist() if n.lower().endswith("resources.pakz")]
            if not names:
                raise ValueError("resources.pakz nao encontrado no zip")
            return read_pakz(z.read(names[0]))
    with open(path, "rb") as f:
        return read_pakz(f.read())

# ---------------------------------------------------------------------------
# M3G (variante Crazyball)
# ---------------------------------------------------------------------------

M3G_ID = b"\xabJSR184\xbb\r\n\x1a\n"
T_GROUP, T_MESH, T_KEYFRAMES, T_ANIMTRACK, T_WORLD, T_INDICES = 9, 14, 19, 2, 22, 27
PROP_ORIENTATION, PROP_TRANSLATION = 268, 275


def _chain_ok(d, p):
    while p < len(d):
        if d[p] not in (0, 1):
            return False
        tot = struct.unpack_from("<I", d, p + 1)[0]
        if tot < 13:
            return False
        p += tot
    return p == len(d)


class M3G:
    def __init__(self, d):
        if d[:12] != M3G_ID:
            raise ValueError("nao e M3G")
        # A secao do header tem tamanhos fora do padrao: le o objeto header e
        # procura onde comeca a cadeia de secoes seguinte.
        p = 12
        hlen = struct.unpack_from("<I", d, p + 10)[0]
        q = p + 14 + hlen + 4
        for k in range(8):
            if _chain_ok(d, q + k):
                q += k
                break
        else:
            raise ValueError("secoes M3G nao encontradas")
        self.objs = [(0, d[p + 14:p + 14 + hlen])]
        p = q
        while p < len(d):
            comp, tot = struct.unpack_from("<BI", d, p)
            body = d[p + 9:p + tot - 4]
            if comp == 1:
                body = zlib.decompress(body)
            o = 0
            while o < len(body):
                t, ln = struct.unpack_from("<BI", body, o)
                self.objs.append((t, body[o + 5:o + 5 + ln]))
                o += 5 + ln
            p += tot

    def get(self, ref):
        return self.objs[ref - 1]

    @staticmethod
    def _obj3d_end(b):
        nt = struct.unpack_from("<I", b, 4)[0]
        p = 8 + 4 * nt
        npar = struct.unpack_from("<I", b, p)[0]
        p += 4
        for _ in range(npar):
            p += 8 + struct.unpack_from("<I", b, p + 4)[0]
        return p

    @staticmethod
    def _skip_transformable(b, p):
        p += 1 + (40 if b[p] else 0)
        p += 1 + (64 if b[p] else 0)
        return p

    def tracks(self, ref):
        b = self.get(ref)[1]
        nt = struct.unpack_from("<I", b, 4)[0]
        return list(struct.unpack_from("<%dI" % nt, b, 8))

    def children(self, ref):
        t, b = self.get(ref)
        assert t in (T_GROUP, T_WORLD), t
        p = self._skip_transformable(b, self._obj3d_end(b)) + 8  # Node + byte extra
        n = struct.unpack_from("<I", b, p)[0]
        return list(struct.unpack_from("<%dI" % n, b, p + 4))

    def root_children(self):
        world = [i + 1 for i, (t, _) in enumerate(self.objs) if t == T_WORLD][0]
        roots = self.children(world)
        return self.children(roots[0])

    def varray(self, ref):
        b = self.get(ref)[1]
        p = self._obj3d_end(b)
        cs, cc, enc, n = struct.unpack_from("<BBBH", b, p)
        p += 5
        fmt = {1: "b", 2: "h"}[cs]
        vals = list(struct.unpack_from("<%d%s" % (n * cc, fmt), b, p))
        if enc == 1:  # delta
            wrap = 1 << (8 * cs)
            for i in range(cc, len(vals)):
                v = (vals[i] + vals[i - cc]) % wrap
                vals[i] = v - wrap if v >= wrap // 2 else v
        return cc, vals

    def vbuf(self, ref):
        """(pos_ref, pos_scale, pos_bias, uv_ref, uv_scale, uv_bias)"""
        b = self.get(ref)[1]
        p = self._obj3d_end(b) + 4  # cor padrao
        pos = struct.unpack_from("<I", b, p)[0]
        pbias = struct.unpack_from("<3f", b, p + 4)
        pscale = struct.unpack_from("<f", b, p + 16)[0]
        p += 20
        _nrm, _col, ntc = struct.unpack_from("<III", b, p)
        p += 12
        if ntc == 0:
            raise ValueError("malha sem coordenadas de textura")
        uv = struct.unpack_from("<I", b, p)[0]
        ubias = struct.unpack_from("<3f", b, p + 4)
        uscale = struct.unpack_from("<f", b, p + 16)[0]
        return pos, pscale, pbias, uv, uscale, ubias[:2]

    def indices(self, ref):
        t, b = self.get(ref)
        assert t == T_INDICES, t
        p = self._obj3d_end(b)
        enc, nb = b[p], b[p + 3]
        nidx = struct.unpack_from("<I", b, p + 4 + nb)[0]
        q = p + 8 + nb
        if enc & 0x7F == 1:
            return list(b[q:q + nidx])
        if enc & 0x7F == 2:
            return list(struct.unpack_from("<%dH" % nidx, b, q))
        raise ValueError("indices com codificacao %#x" % enc)

    def mesh(self, ref):
        """(vbuf_ref, [indices de todos os submeshes])"""
        t, b = self.get(ref)
        assert t == T_MESH, t
        p = self._skip_transformable(b, self._obj3d_end(b)) + 8
        vb, nsub = struct.unpack_from("<II", b, p)
        idx = []
        for i in range(nsub):
            ib, _app = struct.unpack_from("<II", b, p + 8 + 8 * i)
            idx += self.indices(ib)
        return vb, idx

    def keyframes(self, ref):
        """(duracao_ms, [(tempo, valores)])"""
        t, b = self.get(ref)
        assert t == T_KEYFRAMES, t
        p = self._obj3d_end(b)
        _interp, _rep, enc, dur, _f0, _f1, cc, n = struct.unpack_from("<BBBIIIII", b, p)
        assert enc == 0
        p += 23
        keys = []
        for _ in range(n):
            tm = struct.unpack_from("<I", b, p)[0]
            keys.append((tm, struct.unpack_from("<%df" % cc, b, p + 4)))
            p += 4 + 4 * cc
        return dur, keys

    def track(self, ref):
        b = self.get(ref)[1]
        return struct.unpack_from("<III", b, self._obj3d_end(b))  # keyframes, controller, propriedade

# ---------------------------------------------------------------------------
# Escrita
# ---------------------------------------------------------------------------

def pad4(buf):
    while len(buf) % 4:
        buf.append(0)


def i16s(vals):
    return struct.pack("<%dh" % len(vals), *vals)


def u16s(vals):
    return struct.pack("<%dH" % len(vals), *vals)


def static_meshes(m3g, count):
    """As `count` primeiras malhas da raiz (a outra metade e o LOD baixo)."""
    refs = [r for r in m3g.root_children() if m3g.get(r)[0] == T_MESH][:count]
    out = []
    for r in refs:
        vb, idx = m3g.mesh(r)
        pos, ps, pb, uv, us, ub = m3g.vbuf(vb)
        _, P = m3g.varray(pos)
        _, U = m3g.varray(uv)
        out.append((P, ps, pb, U, us, ub, idx))
    return out


def write_zgm(path, meshes):
    head = bytearray(b"ZGM1" + struct.pack("<HH", len(meshes), 0))
    table_at = len(head)
    head += bytes(4 * len(meshes))
    body = head
    for i, (P, ps, pb, U, us, ub, idx) in enumerate(meshes):
        pad4(body)
        struct.pack_into("<I", body, table_at + 4 * i, len(body))
        nv = len(P) // 3
        body += struct.pack("<HH", nv, len(idx))
        body += struct.pack("<4f3f", ps, *pb, us, *ub)
        body += i16s(P)
        pad4(body)
        body += i16s(U)
        body += u16s(idx)
    pad4(body)
    with open(path, "wb") as f:
        f.write(body)


def write_zga(path, m3g):
    sets = m3g.root_children()
    uv0 = idx0 = None
    anims = []
    for s in sets:
        anchor, frames_group = m3g.children(s)
        tracks = {}
        for tr in m3g.tracks(anchor):
            ks, _ctl, prop = m3g.track(tr)
            tracks[prop] = m3g.keyframes(ks)
        dur, pos_keys = tracks[PROP_TRANSLATION]
        _, rot_keys = tracks[PROP_ORIENTATION]
        frames = []
        for fi, fr in enumerate(m3g.children(frames_group)):
            vb, idx = m3g.mesh(fr)
            pos, ps, pb, uv, us, ub = m3g.vbuf(vb)
            _, U = m3g.varray(uv)
            if uv0 is None:
                uv0, idx0, us0, ub0 = U, idx, us, ub
            elif U != uv0 or idx != idx0 or us != us0 or tuple(ub) != tuple(ub0):
                raise ValueError("frames do corpo com UV/indices diferentes")
            _, P = m3g.varray(pos)
            frames.append((ps, pb, pos_keys[fi][1], rot_keys[fi][1], P))
        if len(frames) != len(pos_keys):
            raise ValueError("frames e keyframes nao batem")
        anims.append((max(1, round(dur / max(1, len(frames) - 1))) if len(frames) > 1 else 42, frames))

    nv = len(uv0) // 2
    out = bytearray(b"ZGA1" + struct.pack("<HHHH", nv, len(idx0), len(anims), 0))
    out += struct.pack("<3f", us0, *ub0)
    out += i16s(uv0)
    out += u16s(idx0)
    pad4(out)
    table_at = len(out)
    out += bytes(4 * len(anims))
    for i, (frame_ms, frames) in enumerate(anims):
        pad4(out)
        struct.pack_into("<I", out, table_at + 4 * i, len(out))
        out += struct.pack("<HH", len(frames), frame_ms)
        for ps, pb, hpos, hquat, P in frames:
            if len(P) != nv * 3:
                raise ValueError("frame com numero de vertices diferente")
            out += struct.pack("<4f3f4f", ps, *pb, *hpos, *hquat)
            out += i16s(P)
            pad4(out)
    with open(path, "wb") as f:
        f.write(out)


def _alpha_block_empty(blk):
    a0, a1 = blk[0], blk[1]
    if a0 == 0 and a1 == 0:
        return True
    bits = int.from_bytes(blk[2:8], "little")
    if a0 > a1:
        pal = [a0, a1] + [((6 - i) * a0 + (i + 1) * a1) // 7 for i in range(6)]
    else:
        pal = [a0, a1] + [((4 - i) * a0 + (i + 1) * a1) // 5 for i in range(4)] + [0, 255]
    return all(pal[(bits >> (3 * i)) & 7] < 8 for i in range(16))


def write_ztx(path, data, crop):
    sig, w, h, _levels, fmt = struct.unpack_from("<5I", data, 0)
    if sig != 0xCCC40002 or fmt not in (0x65, 0x66):
        raise ValueError("atitc desconhecido (%#x, %#x)" % (sig, fmt))
    rgba = fmt == 0x66
    bs = 16 if rgba else 8
    bw, bh = w // 4, h // 4
    blocks = data[24:24 + bw * bh * bs]
    x0, y0, x1, y1 = 0, 0, bw, bh
    if rgba and crop:
        used = [(bx, by) for by in range(bh) for bx in range(bw)
                if not _alpha_block_empty(blocks[(by * bw + bx) * bs:(by * bw + bx) * bs + 8])]
        if used:
            x0 = min(u[0] for u in used); x1 = max(u[0] for u in used) + 1
            y0 = min(u[1] for u in used); y1 = max(u[1] for u in used) + 1
        else:
            x0, y0, x1, y1 = 0, 0, 1, 1
    out = bytearray(b"ZTX1" + struct.pack("<6HB3x", w, h, x0 * 4, y0 * 4, (x1 - x0) * 4, (y1 - y0) * 4, 1 if rgba else 0))
    for by in range(y0, y1):
        out += blocks[(by * bw + x0) * bs:(by * bw + x1) * bs]
    with open(path, "wb") as f:
        f.write(out)

# ---------------------------------------------------------------------------

MESHES = [  # (arquivo M3G, saida, quantas malhas do LOD alto)
    ("Zeeboid_Head.m3g", "head.zgm", 5),
    ("Zeeboid_Nose.m3g", "nose.zgm", 9),
    ("Zeeboid_Hair.m3g", "hair.zgm", 57),
    ("Zeeboid_Beard.m3g", "beard.zgm", 5),
    ("Zeeboid_Mustache.m3g", "mustache.zgm", 1),
    ("Zeeboid_Glasses.m3g", "glasses.zgm", 1),
]
BODIES = [("Zeeboid_Body.m3g", "body_m.zga"), ("Zeeboid_Body_female.m3g", "body_f.zga")]
TEXTURE_DIRS = {  # pasta no pakz -> (prefixo de saida, recortar ao alfa)
    "SkinsTextures": ("", False),
    "BodiesTextures": ("", False),
    "EyesTextures": ("", True),
    "EyebrowsTextures": ("", True),
    "MouthsTextures": ("", True),
    "MarksTextures": ("", True),
    "SpecksTextures": ("", True),
    "BeardTextures": ("", True),
    "MustachesTextures": ("", True),
    "GlassesTextures": ("", True),
}


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    out = sys.argv[2] if len(sys.argv) > 2 else "zeeboid"
    os.makedirs(os.path.join(out, "tex"), exist_ok=True)

    files = load_input(sys.argv[1])
    for src, dst, count in MESHES:
        write_zgm(os.path.join(out, dst), static_meshes(M3G(files[src]), count))
        print("  ", dst)
    for src, dst in BODIES:
        write_zga(os.path.join(out, dst), M3G(files[src]))
        print("  ", dst)
    n = 0
    for name, data in sorted(files.items()):
        parts = name.split("/")
        if len(parts) == 3 and parts[0] == "textures" and parts[1] in TEXTURE_DIRS and name.endswith(".atitc"):
            _, crop = TEXTURE_DIRS[parts[1]]
            write_ztx(os.path.join(out, "tex", parts[2][:-6] + ".ztx"), data, crop)
            n += 1
    print("   %d texturas em tex/" % n)
    print("ok:", out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
