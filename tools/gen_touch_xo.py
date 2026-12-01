# Genera los botones táctiles del estilo "XO": las mismas teclas verdes de la ayuda del juego
# (lang/images/help/controles.png), recortadas tal cual y agrandadas en píxeles duros.
# Uso: python tools/gen_touch_xo.py   (escribe data/ui/touch_xo_*.png)
import os
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'games', 'garra', 'assets', 'lang', 'images', 'help', 'controles.png')
OUT = os.path.join(ROOT, 'data', 'ui')
SCALE = 6

KEYS = {   # x, y del recuadro verde de cada tecla (21x17) en controles.png
    's': (246, 49), 'up': (246, 111), 'left': (224, 120), 'right': (268, 120), 'down': (246, 129), 'x': (246, 203),
}

def is_green(p):
    return p[3] > 0 and p[1] > p[0] + 30 and p[1] > p[2] + 20

def cut(img, x, y):
    w, h = 21, 17
    box = (x - 2, y - 2, x + w + 2, y + h + 2)
    c = img.crop(box).convert('RGBA')
    px = c.load()
    W, H = c.size
    # Solo la tecla del centro (las vecinas de la cruceta quedan afuera): relleno desde el medio.
    green = [[False] * H for _ in range(W)]
    st = [(W // 2, H // 2 + 3)]
    while st:
        i, j = st.pop()
        if not (0 <= i < W and 0 <= j < H) or green[i][j] or not is_green(px[i, j]): continue
        green[i][j] = True
        st += [(i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1)]
    # Forma de la tecla: el relleno del contorno verde (incluye la letra blanca) más un borde de 1 píxel.
    inside = [[False] * H for _ in range(W)]
    for j in range(H):
        cols = [i for i in range(W) if green[i][j]]
        if cols:
            for i in range(min(cols), max(cols) + 1): inside[i][j] = True
    for i in range(W):
        rows = [j for j in range(H) if green[i][j]]
        if not rows:
            for j in range(H): inside[i][j] = inside[i][j] and False
    keep = [[False] * H for _ in range(W)]
    for i in range(W):
        for j in range(H):
            if any(inside[i + di][j + dj] for di in (-1, 0, 1) for dj in (-1, 0, 1) if 0 <= i + di < W and 0 <= j + dj < H):
                keep[i][j] = True
    for i in range(W):
        for j in range(H):
            if not keep[i][j]:
                px[i, j] = (0, 0, 0, 0)
            elif not inside[i][j]:
                px[i, j] = (8, 30, 8, 255)   # contorno oscuro
    return c

def blank(key):
    # Tecla sin símbolo: los píxeles claros del centro pasan al verde de alrededor.
    k = key.copy(); px = k.load(); W, H = k.size
    for i in range(5, W - 5):
        for j in range(3, H - 6):
            r, g, b, a = px[i, j]
            if a and r > 150 and g > 150 and b > 150:
                px[i, j] = px[4, j] if is_green(px[4, j]) else (40, 150, 40, 255)
    return k

def main():
    img = Image.open(SRC).convert('RGBA')
    keys = {n: cut(img, x, y) for n, (x, y) in KEYS.items()}
    keys['back'] = keys['left']
    p = blank(keys['up']); px = p.load()
    cx = p.size[0] // 2
    for j in range(6, 12):
        for i in (cx - 3, cx - 2, cx + 1, cx + 2):
            px[i, j] = (255, 255, 255, 255)
    keys['pause'] = p
    for n, k in keys.items():
        k.resize((k.size[0] * SCALE, k.size[1] * SCALE), Image.NEAREST).save(os.path.join(OUT, 'touch_xo_%s.png' % n))
    print('ok', sorted(keys))

if __name__ == '__main__':
    main()
