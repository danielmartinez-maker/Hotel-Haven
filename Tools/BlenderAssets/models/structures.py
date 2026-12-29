"""Chunky building pieces: floors, walls, doors, windows, lifts and stairs."""
from __future__ import annotations

import math

from .furnishings import rows


# --- floors -------------------------------------------------------------------

def floor(m, w, d, h, o):
    c, a = o.c or 'oak', o.a or 'wood'
    base = h * .55
    m.box('Slab', 0, 0, 0, w, d, base, o.f or a, soft=0)
    top, gap = h - base, .012

    def tile(x, y, tw, td, color, name='Tile'):
        m.box(name, x, y, base, tw - gap, td - gap, top, color, soft=.008)

    if o.style == 'plank':
        for i, y in enumerate(rows(5, d)):
            split = (.35, .62, .2, .75, .48)[i]
            for x0, x1 in ((0, split), (split, 1)):
                tile((x0 + x1) / 2 * w - w / 2, y, (x1 - x0) * w, d / 5, (c, a)[(i + (x0 > 0)) % 2], 'Plank')
    elif o.style == 'parquet':
        for i, x in enumerate(rows(4, w)):
            for j, y in enumerate(rows(4, d)):
                along = (i + j) % 2
                for k in (-1, 1):
                    if along:
                        tile(x + k * w / 16, y, w / 8, d / 4, (c, a)[k > 0], 'Block')
                    else:
                        tile(x, y + k * d / 16, w / 4, d / 8, (c, a)[k > 0], 'Block')
    elif o.style == 'chevron':
        for i, x in enumerate(rows(4, w)):
            for j, y in enumerate(rows(5, d)):
                shift = d * .05 * (1 if i % 2 else -1)
                m.box('Block', x, y + shift * .4, base, w / 4 - gap, d / 5 * .72, top, (c, a)[(i + j) % 2],
                      rot=(0, 0, 12 if i % 2 else -12), soft=.008)
    elif o.style == 'carpet':
        m.box('Pile', 0, 0, base, w - gap, d - gap, top * .9, c, soft=.015)
        if o.border:
            m.box('Border', 0, 0, base + top * .06, w * .84, d * .84, top * .9, a)
            m.box('Centre', 0, 0, base + top * .1, w * .76, d * .76, top * .9, c)
        for x, y in ((-.25, -.25), (.25, .25), (-.25, .25), (.25, -.25)) if o.dots else ():
            m.box('Motif', x * w, y * d, base + top * .1, .09, .09, top * .9, a, rot=(0, 0, 45), soft=.006)
    elif o.style == 'inlay':
        tile(0, 0, w, d, c)
        m.box('InlayDiamond', 0, 0, base + top * .05, w * .5, d * .5, top, a, rot=(0, 0, 45), soft=.008)
        m.box('InlayCore', 0, 0, base + top * .1, w * .24, d * .24, top, 'gold', rot=(0, 0, 45), soft=.008)
    elif o.style == 'bricks':
        for i, y in enumerate(rows(4, d)):
            edges = (0, .5, 1) if i % 2 else (0, .25, .75, 1)
            for k, (x0, x1) in enumerate(zip(edges, edges[1:])):
                tile((x0 + x1) / 2 * w - w / 2, y, (x1 - x0) * w, d / 4, (c, a)[(i + k) % 2], 'Paver')
    else:
        n = int(o.n or 3)
        for i, x in enumerate(rows(n, w)):
            for j, y in enumerate(rows(n, d)):
                tile(x, y, w / n, d / n, (c, a)[(i + j) % 2] if o.check else (a if (i * 2 + j * 3) % 7 == 0 else c))


def raised_floor(m, w, d, h, o):
    for i, x in enumerate(rows(2, w)):
        for j, y in enumerate(rows(2, d)):
            m.box('Panel', x, y, h - .06, w / 2 - .012, d / 2 - .012, .06, ('grey', 'steel')[(i + j) % 2])
            m.post('Pedestal', x, y, .03, .05, h - .09, 'slate')
            m.box('Foot', x, y, 0, .18, .18, .04, 'charcoal')


def ramp(m, w, d, h, o):
    c = o.c or 'concrete'
    low, high = .04, h * (.72 if o.rails else 1)
    m.wedge('Ramp', 0, 0, w, d, low, high, c)
    for i, y in enumerate(rows(5, d * .94)):
        z = low + (high - low) * (y / d + .5)
        m.box('Grip', 0, y, z - .012, w * .72, .05, .024, 'mustard' if o.rails else 'stone',
              rot=(math.degrees(math.atan2(high - low, d)), 0, 0), soft=.006)
    for sx in (-1, 1):
        m.wedge('Kerb', sx * (w / 2 - .05), 0, .09, d, low + .05, high + .05, 'stone')
        if o.rails:
            for y in rows(3, d * .95):
                m.post('RailPost', sx * (w / 2 - .05), y, 0, .03, low + (high - low) * (y / d + .5) + .55, 'slate')
            m.box('HandRail', sx * (w / 2 - .05), 0, (low + high) / 2 + .52, .06, math.hypot(d, high - low), .07, 'teal',
                  rot=(math.degrees(math.atan2(high - low, d)), 0, 0))


def steps(m, w, d, h, o):
    n = int(o.n or 4)
    for i in range(n):
        m.box(f'Step_{i}', 0, d * i / n / 2, h * i / n, w * (1 - .0 * i), d * (1 - i / n), h / n, o.c or ('stone', 'cream')[i % 2])
    if o.rail:
        for sx in (-1, 1):
            m.box('Cheek', sx * (w / 2 - .06), 0, 0, .12, d, h * .5, 'concrete')


# --- walls ----------------------------------------------------------------------

def wall(m, w, d, h, o):
    c, a, trim = o.c or 'cream', o.a or 'white', o.f or 'white'
    core = d * .62
    m.box('WallCore', 0, d / 2 - core / 2, 0, w, core, h, c, soft=.006)
    y = d / 2 - core - .012
    style = o.style or 'plain'
    if not o.bare:
        m.box('Skirting', 0, y + .008, 0, w, d * .34, min(.16, h * .1), trim)
        m.box('Crown', 0, y + .008, h - min(.12, h * .08), w, d * .34, min(.12, h * .08), trim)
    t = max(.03, d * .3)
    low, high = min(.18, h * .12), h - min(.14, h * .1)
    if o.bare:
        low, high = 0, h
    if style in ('tile', 'brick', 'stone'):
        lines = max(3, round((high - low) / {'tile': .30, 'brick': .20, 'stone': .36}[style]))
        for i in range(lines):
            edges = (0, .5, 1) if i % 2 else (0, .25, .75, 1)
            if style == 'tile':
                edges = (0, 1 / 3, 2 / 3, 1)
            z = low + (high - low) * i / lines
            for k, (x0, x1) in enumerate(zip(edges, edges[1:])):
                bulge = .006 * ((i * 3 + k * 5) % 3)
                m.box(style.capitalize(), ((x0 + x1) / 2 - .5) * w, y - bulge / 2, z + .005, (x1 - x0) * w - .014, t + bulge,
                      (high - low) / lines - .014, a if (i * 2 + k) % 5 == 0 else c, soft=.01)
    elif style in ('panel', 'padded', 'acoustic', 'moulding'):
        cols, lines = {'panel': (3, 1), 'padded': (2, 4), 'acoustic': (7, 1), 'moulding': (2, 2)}[style]
        for i, x in enumerate(rows(cols, w * .98)):
            for j in range(lines):
                ph = (high - low - .04) / lines
                z = low + .02 + ph * j
                if style == 'moulding':
                    m.box('Moulding', x, y, z + .03, w / cols - .10, t, ph - .08, a)
                    m.box('MouldingInner', x, y - .012, z + .08, w / cols - .22, t, ph - .18, c)
                else:
                    m.box('Panel', x, y, z, w * .98 / cols - (.02 if style != 'acoustic' else .05), t * (1.5 if style == 'padded' else 1), ph - .02,
                          a if style != 'panel' or i % 2 else c, soft=.03 if style == 'padded' else None)
    elif style == 'botanical':
        m.box('Dado', 0, y, .12, w, t, h * .30, 'white')
        m.box('DadoRail', 0, y - .012, .12 + h * .30, w, t, .06, 'oak')
        for i, x in enumerate(rows(3, w * .9)):
            for j in range(3):
                z = h * (.52 + .15 * j) + (.09 if i % 2 else 0)
                m.blob('Leaf', x - .06, y - .01, z, .05, .025, .11, 'leaf', 0, rot=(0, -35, 0))
                m.blob('Leaf', x + .06, y - .01, z, .05, .025, .11, 'green', 0, rot=(0, 35, 0))
                if (i + j) % 2:
                    m.blob('Bloom', x, y - .01, z + .10, .045, .03, .045, 'coral', 0)
    elif style == 'deco':
        for i, x in enumerate(rows(3, w * .96)):
            for j in range(5):
                z = low + (high - low) * j / 5
                m.box('DecoStem', x, y, z + .04, .035, t, .34, 'gold')
                for sx in (-1, 1):
                    m.box('DecoFan', x + sx * .10, y, z + .10, .03, t, .26, a, rot=(0, sx * 34, 0))
    elif style == 'accent':
        m.box('Swatch', 0, y, low + .02, w * .94, t * .8, high - low - .04, c)
        m.box('SwatchBand', 0, y - .01, h * .36, w * .96, t * .8, .05, a)
    if o.rail:
        m.box('ChairRail', 0, y - .012, h * .36, w, d * .3, .09, o.rail)


def strip(m, w, d, h, o):
    """Trims, cornices, kerbs and gutters: stacked long blocks."""
    c = o.c or 'cream'
    n = int(o.n or 2)
    for i in range(n):
        k = 1 - .28 * i / max(1, n - 1) if n > 1 else 1
        if o.flare:
            k = .55 + .45 * i / max(1, n - 1)
        m.box(f'Moulding_{i}', 0, d * (1 - k) / 2, h * i / n, w, d * k, h / n, c if i % 2 == 0 else (o.a or c))
    if o.dentils:
        for x in rows(7, w * .96):
            m.box('Dentil', x, -d * .16, h * .30, w * .07, d * .5, h * .24, o.a or 'white')
    if o.stripe:
        for x in rows(2, w):
            m.box('Stripe', x, -d * .02, h * .5, w * .25, d * .98, h * .505, o.stripe)


def corner(m, w, d, h, o):
    m.box('TrimA', 0, d * .25, 0, w, d * .5, h, o.c or 'white', soft=.01)
    m.box('TrimB', w * .25, -d * .05, 0, w * .5, d * .85, h, o.a or o.c or 'white', soft=.01)
    if o.stripe:
        for i in range(5):
            m.box('Stripe', 0, 0, h * (.05 + .19 * i), w * 1.02, d * 1.02, h * .07, o.stripe)


def grille(m, w, d, h, o):
    c = o.c or 'slate'
    for sx in (-1, 1):
        m.box('FrameSide', sx * (w / 2 - .05), 0, 0, .10, d, h, c)
    for z in (0, h - .10):
        m.box('FrameRail', 0, 0, z, w - .18, d, .10, c)
    m.box('Shadow', 0, d * .25, .08, w - .16, d * .3, h - .16, 'black')
    n = max(3, round(h / .13))
    for i in range(n):
        m.box('Slat', 0, -d * .06, .12 + (h - .24) * i / n, w - .20, d * .62, .045, o.a or 'grey', rot=(-28, 0, 0))


def column(m, w, d, h, o):
    c, a = o.c or 'stone', o.a or 'cream'
    m.box('Base', 0, 0, 0, w, d, h * .06, a)
    m.box('BaseStep', 0, 0, h * .06, w * .88, d * .88, h * .04, c)
    if o.round:
        m.post('Shaft', 0, 0, h * .10, w * .38, h * .80, c, top=.90, sides=10)
        m.post('Collar', 0, 0, h * .86, w * .40, h * .025, 'gold' if o.gold else a, sides=10)
    else:
        m.box('Shaft', 0, 0, h * .10, w * .76, d * .76, h * .80, c)
        for z in (.16, .80):
            m.box('Band', 0, 0, h * z, w * .80, d * .80, h * .03, 'gold' if o.gold else a)
    m.box('CapitalStep', 0, 0, h * .90, w * .88, d * .88, h * .04, c)
    m.box('Capital', 0, 0, h * .94, w, d, h * .06, a)


def arch(m, w, d, h, o):
    c, a = o.c or 'stone', o.a or 'cream'
    post = w * .18
    for sx in (-1, 1):
        x = sx * (w / 2 - post / 2)
        m.box('Base', x, 0, 0, post * 1.0, d, h * .07, a)
        m.box('Jamb', x, 0, h * .07, post * .84, d * .84, h * .62, c)
        m.box('Impost', x, 0, h * .69, post, d, h * .05, a)
    r = w / 2 - post * .42
    for i in range(7):
        angle = math.radians(12 + 26 * i)
        color = a if i == 3 else (c, a)[i % 2]
        m.box(f'Voussoir_{i}', math.cos(angle) * r, 0, h * .74 + math.sin(angle) * (h * .19) - .11, w * .20, d * (.95 if i == 3 else .84), .22,
              color, rot=(0, -math.degrees(angle) + 90, 0))
    m.box('Lintel', 0, 0, h * .955, w * .9, d * .84, h * .045, c)


# --- openings ---------------------------------------------------------------------

def _frame(m, w, d, h, c, t=.10, sill=False):
    for sx in (-1, 1):
        m.box('FrameSide', sx * (w / 2 - t / 2), 0, 0, t, d, h, c)
    m.box('FrameTop', 0, 0, h - t, w - t * 1.9, d, t, c)
    if sill:
        m.box('FrameSill', 0, 0, 0, w - t * 1.9, d, t * .9, c)


def _leaf(m, name, x, z, w, h, t, c, o, hinge, y=0.0):
    a = o.a or 'oak'
    pivot = (x + hinge * w / 2, y, z)
    top = m.box(name, x, y, z, w, t, h, c, pivot=pivot)
    f = y - t / 2 - .006
    handle = x - hinge * (w / 2 - .11)
    if o.glass:
        m.box(name + 'Glass', x, y, z + h * (.10 if o.glass == 'full' else .52), w * .72, t * 1.12, h * (.80 if o.glass == 'full' else .34),
              'glass', pivot=pivot)
    elif o.style == 'vent':
        for i in range(5):
            m.box(name + 'Louvre', x, f, z + h * (.12 + .045 * i), w * .62, .03, .035, 'charcoal', pivot=pivot)
    elif o.style != 'flat':
        for z0, ph in ((.08, .36), (.52, .38)):
            m.box(name + 'Panel', x, f, z + h * z0, w * .68, .03, h * ph, a, pivot=pivot)
            m.box(name + 'Inset', x, f - .012, z + h * (z0 + .04), w * .50, .03, h * (ph - .08), c, pivot=pivot)
    if o.push:
        m.box(name + 'PushBar', x, f - .05, z + h * .45, w * .8, .05, .07, o.push, pivot=pivot)
        m.box(name + 'PushPlate', x, f - .01, z + h * .44, w * .84, .04, .11, 'steel', pivot=pivot)
    else:
        m.box(name + 'HandlePlate', handle, f - .005, z + h * .43, .07, .03, .20, 'gold', pivot=pivot)
        m.box(name + 'Handle', handle + hinge * .04, f - .045, z + h * .49, .14, .035, .035, 'gold', pivot=pivot)
    if o.kick:
        m.box(name + 'KickPlate', x, f, z + .03, w * .90, .025, h * .10, 'steel', pivot=pivot)
    return top


def door(m, w, d, h, o):
    c = o.c or 'teal'
    lift = .16 if o.sign or o.arch else 0
    _frame(m, w, d, h, o.f or 'cream')
    inner, tall, t = w - .22, h - .12, min(.07, d * .4)
    if o.double:
        for side, sx in (('L', -1), ('R', 1)):
            _leaf(m, f'MOV_DoorLeaf_{side}', sx * inner / 4, .012, inner / 2 - .012, tall, t, c, o, sx)
    else:
        _leaf(m, 'MOV_DoorLeaf', 0, .012, inner, tall, t, c, o, -1)
    m.box('Threshold', 0, 0, 0, w - .18, d * .8, .012, 'gold' if o.a else 'steel', soft=0)
    f = -d / 2 - .005
    if o.number:
        m.box('NumberPlate', 0, -t / 2 - .02, h * .80, .22, .03, .11, 'gold')
    if o.sign:
        m.box('Sign', 0, f + .015, h - .10, w * .34, .04, .09, o.sign)
    if o.pad:
        m.box('Keypad', w / 2 - .05, f, h * .48, .07, .04, .16, 'black')
        m.box('KeypadLight', w / 2 - .05, f - .02, h * .54, .035, .02, .03, 'green', soft=0)
    if o.low:
        m.box('PushButton', w / 2 - .05, f, h * .38, .07, .04, .07, 'blue')


def sliding(m, w, d, h, o):
    _frame(m, w, d, h, o.f or 'charcoal', .09)
    name = 'MOV_PocketPanel' if o.pocket else 'MOV_SlidingPanel'
    m.box('Track', 0, -d * .1, h - .17, w - .18, d * .6, .08, 'steel')
    panels = 1 if o.pocket else 2
    for i in range(panels):
        pw = (w - .18) / 2 + .04
        x = (-1 if i == 0 else 1) * (w - .18) / 4
        y = (-.24 if i == 0 else .20) * d
        if o.pocket:
            m.box('PocketWall', (w - .18) / 4, d * .1, .02, pw, d * .6, h - .18, 'cream')
            m.box(name, x, -d * .24, .02, pw, .05, h - .18, 'oak')
            for z in (.10, .55):
                m.box('PocketInset', x, -d * .24 - .03, h * z, pw * .66, .025, h * .30, 'wood', pivot=(x, y, 0))
        else:
            m.box(f'{name}_{i}', x, y, .02, pw, .035, h - .18, 'glass')
            m.box(f'{name}Rail_{i}', x, y, .02, pw, .05, .14, o.a or 'steel')
            m.box(f'{name}Head_{i}', x, y, h - .25, pw, .05, .09, o.a or 'steel')
        m.box('Pull', x + (.16 if i == 0 else -.16) * pw * 2, y - .05, h * .40, .035, .04, h * .18, 'gold')
    if o.sensor:
        m.box('Header', 0, 0, h - .10, w, d * 1.0, .10, 'teal')
        m.box('Sensor', 0, -d / 2, h - .09, .18, .05, .06, 'black')


def revolving(m, w, d, h, o):
    m.post('Drum', 0, 0, h - .22, w / 2, .22, 'gold', sides=12)
    m.post('DrumBand', 0, 0, h - .15, w / 2 * 1.0, .06, 'teal', sides=12)
    m.post('Mat', 0, 0, 0, w * .47, .03, 'charcoal', sides=12)
    m.post('CentrePost', 0, 0, .03, .05, h - .25, 'gold')
    for i in range(4):
        a = math.radians(i * 90 + 45)
        x, y = math.cos(a) * w * .22, math.sin(a) * w * .22
        m.box(f'MOV_RevolvingLeaf_{i}', x, y, .05, w * .40, .035, h - .29, 'glass', rot=(0, 0, i * 90 + 45))
        m.box(f'MOV_RevolvingLeafRail_{i}', x, y, .05, w * .41, .05, .14, 'gold', rot=(0, 0, i * 90 + 45))
        m.box(f'MOV_RevolvingLeafBar_{i}', x, y, h * .42, w * .34, .07, .05, 'gold', rot=(0, 0, i * 90 + 45))
    for sx in (-1, 1):
        for k in (-1, 0, 1):
            a = math.radians(k * 24 + (0 if sx > 0 else 180))
            m.box('CurvedGlass', math.cos(a) * w * .47, math.sin(a) * w * .47, .03, .035, w * .20, h - .24, 'glass', rot=(0, 0, math.degrees(a)))
            m.post('DrumPost', math.cos(a + .21) * w * .47, math.sin(a + .21) * w * .47, 0, .03, h - .2, 'gold')


def dock_door(m, w, d, h, o):
    _frame(m, w, d, h, 'charcoal', .13)
    n = 6
    for i in range(n):
        z = .02 + (h - .16) * i / n
        m.box(f'MOV_DockPanel_{i}', 0, 0, z, w - .25, .07, (h - .16) / n - .015, 'steel' if i != 3 else 'sky')
        m.box('DockRib', 0, -.045, z + (h - .16) / n * .4, w - .34, .025, .05, 'grey' if i != 3 else 'steel')
    for sx in (-1, 1):
        for k in range(4):
            m.box('HazardStripe', sx * (w / 2 - .065), -d / 2, .1 + k * .3, .10, .025, .14, 'mustard')
    m.box('PullHandle', 0, -.07, .10, .3, .04, .05, 'coral')


def elevator(m, w, d, h, o):
    c = o.c or 'gold'
    jamb = .20
    for sx in (-1, 1):
        m.box('Jamb', sx * (w / 2 - jamb / 2), 0, 0, jamb, d, h, 'cream' if not o.service else 'slate')
    m.box('Header', 0, 0, h - .30, w - jamb * 1.9, d, .30, 'cream' if not o.service else 'slate')
    inner = w - jamb * 2
    m.box('Shaft', 0, d * .3, .02, inner, d * .3, h - .32, 'dark' if o.open or o.gate else 'black')
    if o.gate:
        for i, x in enumerate(rows(7, inner)):
            m.box(f'MOV_ElevatorDoor_{i}', x, -.02, .03, .05, .05, h - .34, 'mustard')
        for z in (.05, h * .4, h - .42):
            m.box('MOV_ElevatorDoorRail', 0, -.03, z, inner, .06, .09, 'charcoal')
    else:
        for side, sx in (('L', -1), ('R', 1)):
            pw = inner / 2 - .008
            x = sx * (inner / 4 if not o.open else inner / 2 - .11)
            pw = pw if not o.open else .22
            m.box(f'MOV_ElevatorDoor_{side}', x, 0, .02, pw, .05, h - .33, c)
            m.box(f'MOV_ElevatorDoorPanel_{side}', x, -.028, .16, pw * .66, .025, h - .62, o.a or 'mustard')
    m.box('IndicatorCase', 0, -d / 2 - .005, h - .22, .34, .04, .13, 'black')
    m.box('IndicatorArrow', 0, -d / 2 - .03, h - .19, .08, .02, .07, 'coral', top=(.1, 1), soft=0)
    m.box('CallPlate', w / 2 - jamb / 2, -d / 2 - .005, h * .42, .09, .03, .20, 'steel')
    for z in (.44, .475):
        m.post('CallButton', w / 2 - jamb / 2, -d / 2 - .025, h * z, .02, .03, 'glow', axis='y')
    m.box('Sill', 0, 0, 0, inner, d * .9, .02, 'steel', soft=0)


def cab(m, w, d, h, o):
    c, a = o.c or 'cream', o.a or 'oak'
    m.box('CabFloor', 0, 0, 0, w, d, .10, 'charcoal')
    m.box('Mat', 0, -.03, .10, w * .82, d * .80, .02, o.mat or 'burgundy')
    m.box('BackWall', 0, d / 2 - .04, .10, w, .08, h - .20, c)
    for sx in (-1, 1):
        m.box('SideWall', sx * (w / 2 - .04), .0, .10, .08, d - .02, h - .20, c)
        m.box('SidePanel', sx * (w / 2 - .09), .02, .24, .03, d * .72, h * .40, a)
        m.box('HandRail', sx * (w / 2 - .14), 0, h * .42, .05, d * .74, .06, 'gold' if not o.heavy else 'mustard')
        m.box('FrontPost', sx * (w / 2 - .07), -d / 2 + .05, .10, .14, .10, h - .20, 'gold' if not o.heavy else 'slate')
    m.box('HandRailBack', 0, d / 2 - .13, h * .42, w * .78, .05, .06, 'gold' if not o.heavy else 'mustard')
    if not o.heavy:
        m.box('Mirror', 0, d / 2 - .10, h * .50, w * .62, .03, h * .32, 'mirror')
    m.box('ButtonPanel', w / 2 - .11, -d * .28, h * .36, .04, .20, .46 if not o.low else .34, 'steel')
    for i in range(6):
        m.box('Button', w / 2 - .135, -d * .28 + (-.045 if i % 2 else .045), h * .39 + (i // 2) * .11, .02, .05, .05, 'glow', soft=0)
    m.box('CabRoof', 0, 0, h - .10, w, d, .10, 'charcoal')
    m.box('CeilingLight', 0, 0, h - .13, w * .5, d * .5, .035, 'glow')
    if o.low:
        m.box('FoldSeat', -w / 2 + .22, .1, .50, .28, .40, .07, 'blue')


def window(m, w, d, h, o):
    c = o.c or 'white'
    glass_h = h if not o.arch else h * .72
    t = .09
    if o.bay:
        side = d * .9
        m.box('BaySeat', 0, .06, .0, w, d * 1.6, .12, 'wood')
        for x, rz in ((0, 0), (-w * .37, -42), (w * .37, 42)):
            pw = w * (.50 if not rz else .28)
            y = -d * .30 if not rz else d * .12
            m.box('BayGlass', x, y, .12, pw, .035, h - .24, 'sky', rot=(0, 0, rz))
            m.box('BayRail', x, y, .12, pw, .08, .09, c, rot=(0, 0, rz))
            m.box('BayHead', x, y, h - .21, pw, .08, .09, c, rot=(0, 0, rz))
            m.box('BayMullion', x, y - .01, .2, .05, .06, h - .4, c, rot=(0, 0, rz))
        for x, y in ((-w * .255, -d * .27), (w * .255, -d * .27), (-w * .47, d * .5), (w * .47, d * .5)):
            m.box('BayPost', x, y, .12, .08, .08, h - .24, c)
        m.box('BayRoof', 0, .06, h - .12, w, d * 1.6, .12, 'teal', top=.9)
        return
    if o.corner:
        for x, y, ww, dd in ((-w / 2, -d / 2 + .05, w, .10), (-.05, 0, .10, d)):
            m.box('CornerSill', x, y, 0, ww, dd, .10, c)
            m.box('CornerHead', x, y, h - .10, ww, dd, .10, c)
        m.box('GlassA', -w / 2, -d / 2 + .05, .10, w - .1, .035, h - .2, 'sky')
        m.box('GlassB', -.05, 0, .10, .035, d - .1, h - .2, 'sky')
        for x, y in ((-w + .05, -d / 2 + .05), (-.05, -d / 2 + .05), (-.05, d / 2 - .05)):
            m.box('CornerPost', x, y, 0, .10, .10, h, c)
        for p in m.parts:
            p.vertices = p.vertices + (0, .5, 0)
        return
    _frame(m, w, d * .7, glass_h, c, t, True)
    m.box('Glass', 0, 0, t, w - t * 1.8, .035, glass_h - t * 1.9, 'sky')
    m.box('Shine', -w * .20, -.022, glass_h * .5, w * .05, .012, glass_h * .30, 'white', rot=(0, 25, 0), soft=0)
    cols, lines = int(o.cols or 2), int(o.lines or 2)
    for i in range(1, cols):
        m.box('Mullion', w * (i / cols - .5), -.01, t, .05, d * .5, glass_h - t * 1.8, c)
    for i in range(1, lines):
        m.box('Transom', 0, -.012, glass_h * i / lines, w - t * 1.8, d * .5, .05, c)
    if not o.plain:
        m.box('Sill', 0, -d * .18, 0, w, d * .64, .07, o.a or 'stone')
    if o.arch:
        for i in range(5):
            a = math.radians(18 + 36 * i)
            m.box('ArchStone', math.cos(a) * (w / 2 - .07), 0, glass_h - .06 + math.sin(a) * (h - glass_h - .04) - .05, w * .27, d * .75, .13,
                  c if i != 2 else 'gold', rot=(0, 90 - math.degrees(a), 0))
        m.box('ArchGlass', 0, .01, glass_h - .02, w * .62, .03, (h - glass_h) * .62, 'sky', top=(.6, 1))
    if o.handles:
        for sx in (-1, 1):
            m.box('Handle', sx * .06, -d * .28, glass_h * .42, .03, .03, .16, 'gold')
    if o.awning:
        awning(m, w, .5, .32, o.at(0, -.20, h - .32))


def awning(m, w, d, h, o):
    x, y, z = o.x or 0, o.y or 0, o.z or 0
    n = max(5, round(w / .22)) | 1
    for i, sx in enumerate(rows(n, w, x)):
        c = (o.a or 'coral', 'white')[i % 2]
        m.box('AwningStripe', sx, y, z + h * .35, w / n, d, .05, c, rot=(28, 0, 0), soft=.008)
        m.box('AwningFlap', sx, y - d * .44, z + h * .02, w / n, .03, h * .42, c, soft=.008)
    m.box('AwningBar', x, y + d * .44, z + h * .82, w, .07, h * .18, 'charcoal')


def canopy(m, w, d, h, o):
    for sx in (-1, 1):
        m.box('PostBase', sx * (w / 2 - .16), -d / 2 + .16, 0, .30, .30, .20, 'stone')
        m.box('Post', sx * (w / 2 - .16), -d / 2 + .16, .20, .15, .15, h - .55, 'gold')
        m.box('WallPost', sx * (w / 2 - .12), d / 2 - .1, 0, .18, .16, h - .36, 'cream')
    m.box('CanopyDeck', 0, 0, h - .36, w, d, .22, 'teal')
    m.box('CanopyTrim', 0, 0, h - .30, w * 1.01, d * 1.01, .06, 'gold')
    m.box('CanopyTop', 0, 0, h - .14, w * .84, d * .84, .14, 'cream')
    m.box('CanopySign', 0, -d / 2 - .02, h - .32, w * .5, .06, .22, 'burgundy')
    for x in rows(5, w * .42):
        m.box('SignLetter', x, -d / 2 - .055, h - .26, .09, .03, .10, 'glow')
    for x in rows(3, w * .7):
        m.post('DownLight', x, 0, h - .40, .07, .05, 'glow')


# --- stairs and rails ------------------------------------------------------------

def _flight(m, x, y, z, w, d, h, n, tread, body):
    for i in range(n):
        dy = d / n
        m.box('Riser', x, y - d / 2 + dy * (i + .5), z, w * .96, dy, h * (i + 1) / n - .05, body, soft=.008)
        m.box('Tread', x, y - d / 2 + dy * (i + .5) - .012, z + h * (i + 1) / n - .05, w, dy + .024, .05, tread, soft=.012)


def _stair_rail(m, x, y, d, h, z, rise, style):
    pitch = math.degrees(math.atan2(rise, d))
    length = math.hypot(d, rise)
    rail = {'metal': 'charcoal', 'grand': 'gold', 'service': 'mustard', 'glass': 'steel'}.get(style, 'walnut')
    if style == 'glass':
        m.box('RailGlass', x, y, z + rise / 2 + .10, .035, length * .94, h * .62, 'glass', rot=(pitch, 0, 0))
    for i, t in enumerate((.04, .27, .5, .73, .96)):
        if style != 'glass' or i in (0, 4):
            m.box('RailPost', x, y + (t - .5) * d, z + rise * t, .05, .05, h, rail if style != 'wood' else 'white')
    m.box('HandRail', x, y, z + rise / 2 + h - .04, .08, length * .98, .07, rail, rot=(pitch, 0, 0))


def stair(m, w, d, h, o):
    y = d / 2 - .15
    tread, body, style = o.c or 'oak', o.a or 'cream', o.style or 'wood'
    rail = .86 if h > 2 else .55
    rise = h - rail
    if o.turn:
        half = d * .52
        back = d - half
        back_y = y + d / 2 - back / 2
        _flight(m, -w / 4, y - d / 2 + half / 2, 0, w / 2, half, rise * .5, 6, tread, body)
        m.box('Landing', -w / 4, back_y, 0, w / 2, back, rise * .5 - .05, body)
        m.box('LandingTop', -w / 4, back_y, rise * .5 - .05, w / 2, back, .05, tread)
        for i in range(4):
            x, top = w * (i + .5) / 8, rise * (.5 + .125 * (i + 1))
            m.box('UpperRiser', x, back_y, 0, w / 8, back * .98, top - .05, body, soft=.008)
            m.box('UpperTread', x - .012, back_y, top - .05, w / 8 + .024, back, .05, tread, soft=.012)
        rail_y = y + d / 2 - .05
        pitch = math.degrees(math.atan2(rise * .5, w / 2))
        m.box('LandingRail', -w / 4, rail_y, rise * .5 + rail - .07, w / 2, .08, .07, 'walnut')
        m.box('UpperRail', w / 4, rail_y, rise * .75 + rail - .07, math.hypot(w / 2, rise * .5), .08, .07, 'walnut', rot=(0, -pitch, 0))
        for x in rows(5, w * .96):
            foot = rise * .5 + max(0, x) / (w / 2) * rise * .5
            m.box('LandingPost', x, rail_y, foot - .05, .05, .05, rail, 'white')
        return
    if o.double:
        for sx in (-1, 1):
            _flight(m, sx * w / 4, y, 0, w / 2 - .03, d, rise * (.5 if sx < 0 else 1), 7, tread, body)
        _stair_rail(m, 0, y, d, rail, 0, rise, style)
    else:
        _flight(m, 0, y, 0, w - .12, d, rise, 9, tread, body)
    if o.runner:
        for i in range(9):
            m.box('Carpet', 0, y - d / 2 + d / 9 * (i + .5) - .016, rise * (i + 1) / 9 - .045, w * .5, d / 9 + .03, .055, o.runner, soft=.008)
    for sx in (-1, 1):
        _stair_rail(m, sx * (w / 2 - .05), y, d, rail, 0, rise, style)
    if o.gate:
        m.box('SecurityGate', 0, y - d / 2 + .02, .05, w * .82, .05, h * .55, 'steel')
        m.box('GateLock', w * .28, y - d / 2 - .02, h * .32, .10, .06, .14, 'coral')
    if o.runner:
        for sx in (-1, 1):
            m.blob('Finial', sx * (w / 2 - .05), y - d / 2 + .08, rail + .12, .09, .09, .09, 'gold')


def railing(m, w, d, h, o):
    c, style = o.c or 'charcoal', o.style or 'bars'
    ends = (-1, 1)
    for sx in ends:
        m.box('NewelPost', sx * (w / 2 - .05), 0, 0, .10, max(d, .08), h, c)
        m.box('NewelCap', sx * (w / 2 - .05), 0, h - .05, .12, max(d, .08) * 1.1, .06, 'gold')
    m.box('TopRail', 0, 0, h - .11, w - .16, max(.06, d * .8), .08, o.f or 'walnut')
    if style != 'rail':
        m.box('BottomRail', 0, 0, .08, w - .16, max(.05, d * .6), .06, c)
    if style == 'glass':
        for x in rows(2, w - .22):
            m.box('GlassPanel', x, 0, .14, w / 2 - .16, .03, h - .26, 'glass')
    elif style == 'stone':
        for x in rows(5, w - .24):
            m.post('Baluster', x, 0, .14, .055, h * .36, 'cream', top=1.3)
            m.post('BalusterTop', x, 0, .14 + h * .36, .07, h - .25 - h * .36, 'cream', top=.7)
    elif style == 'rail':
        m.box('LowRail', 0, 0, h * .5, w - .16, .05, .06, c)
    else:
        for x in rows(max(5, round(w / .16)), w - .2):
            m.box('Bar', x, 0, .13, .03, .03, h - .23, c)
    if o.corner:
        m.box('ReturnRail', w / 2 - .05, .0, h - .11, .07, max(d, .3), .08, o.f or 'walnut')


def landing(m, w, d, h, o):
    y0 = d / 2 - .15
    deck = h * .34
    m.box('Deck', 0, y0, deck - .14, w, d, .14, o.c or 'cream')
    m.box('DeckTop', 0, y0, deck - .01, w * .96, d * .96, .04, o.a or 'oak')
    for sx in (-1, 1):
        for sy in (-1, 1):
            m.box('Pier', sx * (w / 2 - .1), y0 + sy * (d / 2 - .1), 0, .14, .14, deck - .13, o.f or 'stone')
        m.box('SideRail', sx * (w / 2 - .04), y0, h - .08, .07, d, .07, 'walnut' if not o.metal else 'charcoal')
        for y in rows(5, d * .98, y0):
            m.box('RailPost', sx * (w / 2 - .04), y, deck, .045, .045, h - deck - .05, 'white' if not o.metal else 'charcoal')
    if o.ladder:
        for z in rows(4, h * .3, deck * .5):
            m.box('Rung', 0, y0 - d / 2, max(.02, z), w * .3, .04, .04, 'mustard')


# --- outside the hotel --------------------------------------------------------------

def facade(m, w, d, h, o):
    c, a = o.c or 'cream', o.a or 'coral'
    y = d / 2 - .14
    t = .26
    if o.kind == 'tower':
        m.box('Base', 0, 0, 0, w, d, .30, 'stone')
        m.box('TowerBody', 0, 0, .30, w * .9, d * .9, h - 1.2, c)
        for z in (1.0, 1.9):
            for sx, sy in ((0, -1), (1, 0), (-1, 0)):
                pw, pd = (w * .42, .07) if sy else (.07, d * .42)
                m.box('Window', sx * w * .45, sy * d * .45, z - .45, pw, pd, .66, 'sky')
                m.box('WindowSill', sx * w * .46, sy * d * .46, z - .52, pw * 1.15 if sy else .12, .12 if sy else pd * 1.15, .07, 'white')
        m.box('Cornice', 0, 0, h - .95, w, d, .16, 'white')
        m.box('Roof', 0, 0, h - .80, w * .94, d * .94, .62, 'teal', top=.28)
        m.post('Finial', 0, 0, h - .20, .04, .20, 'gold', top=.4)
        return
    m.box('WallBody', 0, y, 0, w, t, h, c)
    m.box('Plinth', 0, y - .06, 0, w * .999, t, .30, 'stone')
    m.box('Cornice', 0, y - .07, h - .18, w, t + .04, .18, 'white')
    if o.kind == 'entrance':
        m.box('DoorRecess', 0, y - .13, .02, 1.5, .08, 2.1, 'dark')
        for sx in (-1, 1):
            m.box('DoorGlass', sx * .36, y - .17, .06, .66, .05, 2.0, 'sky')
            m.box('DoorPull', sx * .09, y - .22, .8, .04, .05, .5, 'gold')
            m.box('SideColumn', sx * 1.05, y - .22, 0, .26, .26, h - .62, 'white')
            m.box('ColumnBase', sx * 1.05, y - .22, 0, .34, .34, .22, 'stone')
        m.box('Portico', 0, y - .34, h - .62, w * .84, .62, .26, 'teal')
        m.box('PorticoTrim', 0, y - .34, h - .66, w * .86, .64, .06, 'gold')
        m.box('Sign', 0, y - .20, h - .34, 1.2, .08, .15, 'burgundy')
        for x in rows(6, 1.0):
            m.box('SignLetter', x, y - .25, h - .31, .09, .03, .09, 'glow')
    else:
        for x in rows(2, w * .9):
            m.box('Window', x, y - .12, .75, w * .30, .08, 1.45, 'sky')
            for sx in (-1, 1):
                m.box('Shutter', x + sx * w * .185, y - .14, .75, w * .07, .07, 1.45, a)
            m.box('Mullion', x, y - .15, .75, .05, .06, 1.45, 'white')
            m.box('Lintel', x, y - .15, 2.2, w * .34, .12, .13, 'white')
            m.box('Sill', x, y - .17, .66, w * .34, .16, .09, 'white')
            if o.kind == 'bay':
                m.box('FlowerBox', x, y - .16, .50, w * .30, .15, .16, 'wood')
                for k, fx in enumerate(rows(4, w * .28, x)):
                    m.blob('Bloom', fx, y - .17, .70, .07, .07, .07, ('coral', 'mustard', 'pink')[k % 3], 0)
        if o.kind == 'balcony':
            m.box('BalconyDeck', 0, y - .50, .42, w * .96, .72, .13, 'stone')
            m.box('BalconyRail', 0, y - .82, 1.08, w * .96, .07, .07, 'charcoal')
            for x in rows(11, w * .94):
                m.box('BalconyBar', x, y - .82, .54, .03, .03, .55, 'charcoal')
            for sx in (-1, 1):
                m.box('BalconySide', sx * w * .465, y - .5, 1.08, .07, .66, .07, 'charcoal')
                m.box('Bracket', sx * w * .3, y - .36, .22, .12, .42, .20, 'white')


def facade_block(m, w, d, h, o):
    """Exterior corner, parapet and pilaster pieces."""
    c, a = o.c or 'cream', o.a or 'stone'
    m.box('Body', 0, 0, 0, w * .94, d * .94, h * .94, c)
    m.box('Foot', 0, 0, 0, w, d, h * .07, a)
    m.box('Cap', 0, 0, h * .92, w, d, h * .08, a)
    if o.quoins:
        for i in range(6):
            m.box('Quoin', 0, 0, h * (.10 + .137 * i), w * (1.0 if i % 2 else .97), d * (.97 if i % 2 else 1.0), h * .10, a)


def corner_wall(m, w, d, h, o):
    c, a = o.c or 'brick', o.a or 'cream'
    y = d / 2 - .09
    for z0, z1 in ((0, 1),):
        m.box('WallA', 0, y, 0, w, .18, h, c)
        m.box('WallB', -w / 2 + .09, y - d / 2, 0, .18, d, h, c)
    for i in range(7):
        k = 1 if i % 2 else .7
        m.box('Quoin', -w / 2 + .15 * k, y + .0, h * (.02 + .14 * i), .34 * k, .21, h * .11, a)
    m.box('Window', w * .12, y - .10, h * .32, w * .42, .05, h * .36, 'sky')
    m.box('Sill', w * .12, y - .12, h * .29, w * .50, .10, h * .03, a)
    m.box('Cornice', 0, y - .02, h * .95, w, .22, h * .05, a)


def fountain(m, w, d, h, o):
    if o.wall:
        y = d / 2 - .1
        m.box('BackWall', 0, y, 0, w, .18, h, 'slate')
        m.box('WaterSheet', 0, y - .11, .30, w * .74, .05, h - .55, 'water')
        for x in rows(4, w * .66):
            m.box('Ripple', x, y - .14, .4 + .3 * abs(x), .04, .03, h * .4, 'sky')
        m.box('Spout', 0, y - .12, h - .26, w * .8, .12, .07, 'gold')
        m.box('Basin', 0, -.06, 0, w, d - .06, .28, 'stone')
        m.box('Water', 0, -.10, .26, w * .88, d * .62, .035, 'water')
        m.box('Crown', 0, y, h - .08, w * 1.0, .22, .08, 'stone')
        return
    r = w / 2
    m.post('BasinRim', 0, 0, 0, r, h * .28, 'stone', sides=8)
    m.post('BasinWater', 0, 0, h * .27, r * .86, .03, 'water', sides=8)
    m.post('Stem', 0, 0, h * .28, r * .16, h * .34, 'cream', top=.8)
    m.post('MidBowl', 0, 0, h * .56, r * .30, h * .12, 'stone', top=1.7)
    m.post('MidWater', 0, 0, h * .67, r * .46, .025, 'water')
    m.post('UpperStem', 0, 0, h * .68, r * .10, h * .14, 'cream')
    m.post('TopBowl', 0, 0, h * .80, r * .14, h * .07, 'stone', top=1.7)
    m.blob('Spray', 0, 0, h * .93, r * .13, r * .13, h * .07, 'sky')
    for i in range(6):
        a = i * math.pi / 3
        m.blob('Droplet', math.cos(a) * r * .52, math.sin(a) * r * .52, h * .50, .04, .04, h * .10, 'sky', 0)
