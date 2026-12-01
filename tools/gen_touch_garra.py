# Genera los botones táctiles "Garra" (estética de las teclas verdes del juego / ceibalitas XO):
# cruceta de 4 teclas redondeadas con flecha blanca, botones redondos S y X, pausa y atrás.
import pygame, math, os
pygame.init()
OUT = os.path.join(os.path.dirname(__file__), '..', 'data', 'ui')
S = 256           # se dibuja grande y se reduce para suavizar los bordes
TOP, BOT = (92, 214, 76), (22, 120, 30)
EDGE, DARK = (10, 52, 14), (14, 70, 18)

def grad_shape(mask):
    s = pygame.Surface((S, S), pygame.SRCALPHA)
    for y in range(S):
        t = y / (S - 1)
        c = [int(TOP[i] + (BOT[i] - TOP[i]) * t) for i in range(3)]
        pygame.draw.line(s, c + [255], (0, y), (S, y))
    s.blit(mask, (0, 0), special_flags=pygame.BLEND_RGBA_MIN)
    return s

def rounded_mask(inset, radius):
    m = pygame.Surface((S, S), pygame.SRCALPHA)
    pygame.draw.rect(m, (255, 255, 255, 255), (inset, inset, S - 2 * inset, S - 2 * inset), border_radius=radius)
    return m

def circle_mask(inset):
    m = pygame.Surface((S, S), pygame.SRCALPHA)
    pygame.draw.circle(m, (255, 255, 255, 255), (S // 2, S // 2), S // 2 - inset)
    return m

def key(shape):
    s = pygame.Surface((S, S), pygame.SRCALPHA)
    outer = rounded_mask(6, 58) if shape == 'sq' else circle_mask(6)
    inner = rounded_mask(20, 46) if shape == 'sq' else circle_mask(20)
    # sombra y borde oscuro
    sh = pygame.Surface((S, S), pygame.SRCALPHA)
    if shape == 'sq': pygame.draw.rect(sh, (0, 0, 0, 90), (10, 16, S - 16, S - 16), border_radius=58)
    else: pygame.draw.circle(sh, (0, 0, 0, 90), (S // 2 + 2, S // 2 + 6), S // 2 - 6)
    s.blit(sh, (0, 0))
    e = outer.copy(); e.fill(EDGE + (255,), special_flags=pygame.BLEND_RGBA_MIN); s.blit(e, (0, 0))
    s.blit(grad_shape(inner), (0, 0))
    # brillo superior
    g = pygame.Surface((S, S), pygame.SRCALPHA)
    if shape == 'sq': pygame.draw.rect(g, (255, 255, 255, 70), (32, 26, S - 64, S * 0.34), border_radius=40)
    else: pygame.draw.ellipse(g, (255, 255, 255, 70), (52, 30, S - 104, S * 0.36))
    s.blit(g, (0, 0))
    return s

def outlined_poly(s, pts, w=10):
    pygame.draw.polygon(s, DARK, pts, w * 2 + 4)
    pygame.draw.polygon(s, DARK, pts)
    pygame.draw.polygon(s, (255, 255, 255), pts)

def arrow(direction):
    s = key('sq')
    c = S / 2
    pts = [(c, c - 70), (c + 62, c + 2), (c + 24, c + 2), (c + 24, c + 64), (c - 24, c + 64), (c - 24, c + 2), (c - 62, c + 2)]
    a = {'up': 0, 'right': 90, 'down': 180, 'left': 270}[direction]
    ra = math.radians(a)
    pts = [(c + (x - c) * math.cos(ra) - (y - c) * math.sin(ra), c + (x - c) * math.sin(ra) + (y - c) * math.cos(ra)) for x, y in pts]
    outlined_poly(s, pts, 6)
    return s

def letter(ch):
    s = key('round')
    f = pygame.font.Font(None, 190)
    t = f.render(ch, True, (255, 255, 255))
    o = f.render(ch, True, DARK)
    r = t.get_rect(center=(S // 2, S // 2 + 8))
    for dx in range(-6, 7, 2):
        for dy in range(-6, 7, 2):
            s.blit(o, r.move(dx, dy))
    s.blit(t, r)
    return s

def pause():
    s = key('round')
    for x in (S // 2 - 34, S // 2 + 12):
        pygame.draw.rect(s, DARK, (x - 4, S // 2 - 52, 30, 104), border_radius=8)
        pygame.draw.rect(s, (255, 255, 255), (x, S // 2 - 48, 22, 96), border_radius=6)
    return s

def back():
    s = key('round')
    c = S / 2
    pts = [(c - 60, c), (c - 4, c - 50), (c - 4, c - 20), (c + 56, c - 20), (c + 56, c + 20), (c - 4, c + 20), (c - 4, c + 50)]
    outlined_poly(s, pts, 6)
    return s

def save(surf, name, size=128):
    pygame.image.save(pygame.transform.smoothscale(surf, (size, size)), os.path.join(OUT, name))

for d in ('up', 'down', 'left', 'right'):
    save(arrow(d), 'touch_garra_%s.png' % d)
save(letter('S'), 'touch_garra_s.png')
save(letter('X'), 'touch_garra_x.png')
save(pause(), 'touch_garra_pause.png')
save(back(), 'touch_garra_back.png')
print('ok')
