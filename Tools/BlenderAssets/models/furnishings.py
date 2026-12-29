"""Blocky furniture, fixtures and props. Every builder is f(model, w, d, h, options)."""
from __future__ import annotations


def rows(count, span, start=0.0):
    """Centres of count equal cells across span."""
    return [start - span / 2 + span * (i + .5) / count for i in range(count)]


# --- small things that sit on furniture ------------------------------------

def _goods(m, kind, x, y, z, w, d, h, i):
    pick = ('coral', 'mustard', 'teal', 'sky', 'lilac')[i % 5]
    if kind == 'linen':
        for k, c in enumerate(('white', 'mint', 'linen')):
            m.box('Linen', x, y, z + k * h * .24, w * .82, d * .8, h * .22, c)
    elif kind == 'bottle':
        for k, bx in enumerate(rows(3, w, x)):
            c = ('green', 'burgundy', 'mustard', 'teal')[(i + k) % 4]
            m.post('Bottle', bx, y, z, min(w * .12, .045), h * .55, c)
            m.post('BottleNeck', bx, y, z + h * .55, min(w * .05, .02), h * .22, c)
    elif kind == 'book':
        for k, bx in enumerate(rows(4, w * .8, x)):
            m.box('Book', bx, y, z, w * .15, d * .6, h * (.6 + .12 * (k % 3)), ('coral', 'navy', 'mustard', 'teal')[k])
    elif kind == 'tub':
        m.box('Tub', x, y, z, w * .8, d * .78, h * .55, pick, top=1.06)
        m.box('TubLid', x, y, z + h * .55, w * .84, d * .82, h * .1, 'white')
    elif kind == 'crate':
        m.box('Crate', x, y, z, w * .82, d * .8, h * .66, 'oak' if i % 2 else 'sand')
        m.box('CrateTape', x, y, z + h * .01, w * .14, d * .82, h * .67, 'cream')
    elif kind == 'tin':
        for bx in rows(2, w, x):
            m.post('Tin', bx, y, z, min(w, d) * .17, h * .5, pick)
    elif kind == 'food':
        m.box('Dish', x, y, z, w * .8, d * .8, h * .12, 'steel')
        for k, bx in enumerate(rows(2, w * .7, x)):
            m.blob('Food', bx, y, z + h * .2, w * .16, d * .24, h * .16, ('orange', 'green', 'red')[(i + k) % 3], 1, square=.7)
    elif kind == 'cake':
        m.post('Plate', x, y, z, min(w, d) * .38, .02, 'white')
        m.post('Cake', x, y, z + .02, min(w, d) * .28, h * .32, ('pink', 'cream', 'walnut')[i % 3])
        m.blob('Cherry', x, y, z + .03 + h * .36, .025, .025, .025, 'red', 0)
    elif kind == 'gift':
        m.box('Gift', x, y, z, w * .5, d * .6, h * .55, pick)
        m.box('GiftRibbon', x, y, z, w * .1, d * .62, h * .57, 'white')
    elif kind == 'glassware':
        for bx in rows(3, w, x):
            m.post('Glass', bx, y, z, min(w * .11, .04), h * .45, 'sky', top=1.25)
    elif kind == 'plates':
        for k in range(4):
            m.post('Plates', x, y, z + k * h * .1, min(w, d) * .36, h * .07, 'white' if k % 2 else 'cream')


def _handle(m, x, y, z, w=.10, color='gold', tall=False):
    m.box('Handle', x, y, z, .025 if tall else w, .03, w if tall else .025, color)


def _screen(m, name, x, y, z, w, h, d=.05, color='screen'):
    m.box(name + 'Case', x, y, z, w, d, h, 'black')
    m.box(name + 'Glow', x, y - d / 2, z + h * .08, w * .90, .012, h * .84, color, soft=.004)


# --- bedroom ----------------------------------------------------------------

def bed(m, w, d, h, o):
    cover, frame = o.c or 'teal', o.f or 'wood'
    base = .30 if not o.low else .20
    back = d / 2
    m.box('Headboard', 0, back - .06, 0, w, .12, h if not o.posts else h * .62, o.head or frame, top=(1, .8))
    if o.head:
        for x in rows(max(2, round(w / .5)), w * .92):
            m.box('HeadboardPad', x, back - .135, h * .48, w * .92 / max(2, round(w / .5)) - .03, .05, h * .42, o.head)
    m.box('BedFrame', 0, -.03, .10, w * .98, d - .10, base - .10, frame)
    m.legs(w * .98, d - .1, .11, .10, 'dark', 'BedLeg')
    if o.wheels:
        m.wheels(w * .8, d * .8, .05)
    m.box('Mattress', 0, -.04, base, w * .94, d - .16, .22, 'white')
    m.box('DuvetFold', 0, -d * .16, base + .10, w * .99, d * .62, .19, cover)
    m.box('DuvetCuff', 0, d * .165, base + .115, w * .995, .17, .19, 'cream')
    count = 1 if w < 1.2 else 2
    for x in rows(count, w * .92):
        m.box('Pillow', x, back - .36, base + .20, w * .92 / count - .07, .34, .15, 'white', top=.84, rot=(12, 0, 0))
    if w > 1.5:
        m.box('Cushion', 0, back - .56, base + .22, .36, .13, .26, o.a or 'mustard', rot=(-20, 0, 0))
    if o.posts:
        for i, (sx, sy) in enumerate(((-1, -1), (1, -1), (-1, 1), (1, 1))):
            m.box(f'BedPost_{i}', sx * (w / 2 - .05), sy * (d / 2 - .05), 0, .10, .10, h - .06, frame)
        for sx in (-1, 1):
            m.box('CanopyRail', sx * (w / 2 - .05), 0, h - .10, .11, d, .10, frame)
        for sy in (-1, 1):
            m.box('CanopyRail', 0, sy * (d / 2 - .05), h - .10, w, .11, .10, frame)
        m.box('CanopyDrape', 0, d / 2 - .12, h - .42, w * .8, .05, .32, cover)
    if o.bare:
        m.parts = [p for p in m.parts if not p.name.startswith(('Duvet', 'Cushion'))]


def crib(m, w, d, h, o):
    m.box('Mattress', 0, 0, .34, w * .88, d * .9, .13, 'white')
    m.box('Blanket', 0, -d * .18, .42, w * .9, d * .48, .09, 'mint')
    m.blob('Bunny', w * .15, d * .28, .56, .08, .08, .10, 'pink', 1)
    for sy in (-1, 1):
        m.box('CribEnd', 0, sy * (d / 2 - .03), .08, w, .06, h - .08, 'cream')
    for sx in (-1, 1):
        m.box('CribRail', sx * (w / 2 - .03), 0, h - .12, .06, d, .07, 'cream')
        m.box('CribRailLow', sx * (w / 2 - .03), 0, .28, .06, d, .07, 'cream')
        for y in rows(6, d * .92):
            m.box('CribBar', sx * (w / 2 - .03), y, .34, .035, .05, h - .44, 'white')
    m.legs(w, d, .12, .07, 'oak', inset=0)


def pillows(m, w, d, h, o):
    for i, (x, c) in enumerate(zip(rows(3, w * .9), ('coral', 'mustard', 'teal'))):
        m.box(f'Pillow_{i}', x, 0, 0, w * .34, d * .7, h * (.9 if i != 1 else 1), c, top=.88, rot=(-10, 0, (i - 1) * -8))


def folded(m, w, d, h, o):
    count = int(o.n or 4)
    for i in range(count):
        m.box(f'Towel_{i}', 0, 0, h * i / count, w * (1 - .03 * (i % 2)), d, h / count * .97,
              ('white', o.c or 'mint', 'cream')[i % 3], soft=.018)


def runner(m, w, d, h, o):
    m.box('Runner', 0, 0, 0, w, d, h, o.c or 'burgundy')
    for sx in (-1, 1):
        m.box('RunnerBand', sx * w * .42, 0, .002, w * .05, d * 1.005, h, 'gold')


def robe(m, w, d, h, o):
    m.box('HookRail', 0, d * .3, h - .10, w * .5, .05, .08, 'wood')
    m.box('Hanger', 0, 0, h * .82, w * .60, .04, .04, 'wood')
    m.box('HangerHook', 0, d * .12, h * .84, .03, .03, h * .13, 'gold')
    m.box('RobeBody', 0, 0, .10, w * .56, d * .75, h * .74, 'white', top=.8)
    for sx in (-1, 1):
        m.box('RobeSleeve', sx * w * .34, 0, h * .36, w * .16, d * .6, h * .44, 'white', rot=(0, sx * -10, 0))
        m.box('RobeLapel', sx * w * .07, -d * .4, h * .50, w * .07, .04, h * .30, 'mint', rot=(0, sx * 12, 0))
    m.box('RobeBelt', 0, 0, h * .40, w * .6, d * .82, .07, 'mint')


# --- storage ----------------------------------------------------------------

def cabinet(m, w, d, h, o):
    """Carcass with a grid of doors or drawers: doors=cols, drawers=rows."""
    c, front = o.c or 'wood', o.a or o.c or 'oak'
    foot = 0 if o.flat or o.wall else (.12 if o.legs else .06)
    if o.legs:
        m.legs(w, d, .13, .07, 'dark')
    elif foot:
        m.box('Plinth', 0, .02, 0, w * .92, d * .86, .08, 'dark')
    m.box('Body', 0, .015, foot, w * .97, d - .06, h - foot - .05, c)
    m.box('Top', 0, 0, h - .06, w, d, .06, o.top or c)
    y, z0, zone = -d / 2 + .015, foot + .03, h - foot - .12
    if o.open:
        zone *= .46
    cols, lines = int(o.doors or 1), int(o.drawers or 1)
    for i, x in enumerate(rows(cols, w * .93)):
        cw = w * .93 / cols - .025
        for j in range(lines):
            ch = zone / lines - .02
            z = z0 + zone * j / lines + .01
            m.box(f'Front_{i}_{j}', x, y, z, cw, .05, ch, 'glass' if o.glass else front)
            if o.glass:
                m.box('Stock', x, 0, z + .01, cw * .8, d * .35, ch * .3, ('coral', 'mustard', 'green')[(i + j) % 3])
            tall = lines == 1
            side = 1 if i % 2 == 0 and cols > 1 else -1
            _handle(m, x if not tall else x + side * (cw / 2 - .05), y - .035,
                    z + ch * (.5 if not tall else .42), min(.16, ch * .4 if tall else cw * .35), o.metal or 'gold', tall)
            if o.vents:
                for v in range(3):
                    m.box('Vent', x, y - .026, z + ch * (.80 + .05 * v), cw * .5, .012, .015, 'charcoal', soft=0)
    if o.open:
        m.box('Niche', 0, y, z0 + zone + .02, w * .88, .05, h - foot - .16 - zone, 'dark')
        for i, x in enumerate(rows(2, w * .7)):
            _goods(m, o.goods or 'book', x, y - .03, z0 + zone + .04, w * .3, .10, (h - zone) * .3, i)
    if o.sign:
        m.box('Label', 0, y - .035, h * .72, w * .32, .03, w * .32, 'white')
        if o.sign == 'cross':
            m.box('CrossA', 0, y - .055, h * .72 + w * .05, w * .08, .02, w * .22, 'green')
            m.box('CrossB', 0, y - .055, h * .72 + w * .12, w * .22, .02, w * .08, 'green')
        elif o.sign == 'bolt':
            m.box('Bolt', 0, y - .055, h * .72 + w * .04, w * .09, .02, w * .24, 'mustard', rot=(0, 22, 0))
        elif o.sign == 'drop':
            m.blob('Drop', 0, y - .05, h * .72 + w * .16, w * .08, .02, w * .10, 'blue', pear=.4)
        elif o.sign == 'lock':
            m.box('SafeKeypad', 0, y - .055, h * .72 + w * .05, w * .2, .02, w * .2, 'charcoal')
            m.post('SafeDial', 0, y - .075, h * .72 + w * .15, w * .05, .04, 'gold', axis='y')
        elif o.sign == 'fan':
            for a in (0, 60, 120):
                m.box('FanBlade', 0, y - .055, h * .72 + w * .13, w * .06, .02, w * .06 * 4, 'slate', rot=(0, a, 0))
    for i, x in enumerate(rows(3, w * .8)):
        if o.on == 'coffee' and i == 1:
            coffee(m, .30, .28, .34, o.at(0, 0, h))
        elif o.on == 'coffee':
            m.post('Mug', x, -.05, h, .045, .09, 'coral' if i else 'white')


def safe(m, w, d, h, o):
    m.box('Body', 0, .01, 0, w, d - .04, h, 'slate')
    m.box('Door', 0, -d / 2 + .02, h * .08, w * .86, .05, h * .84, 'charcoal')
    m.post('Dial', w * .16, -d / 2 - .015, h * .5, h * .13, .05, 'gold', axis='y')
    m.box('Keypad', -w * .2, -d / 2 - .008, h * .42, w * .2, .03, h * .3, 'screen')


def shelf(m, w, d, h, o):
    """Open shelving stocked with goods."""
    c, tiers = o.c or 'wood', int(o.n or 4)
    base = .16 if o.wheels else .06
    if o.wheels:
        m.wheels(w * .85, d * .75, .07)
    for i, (sx, sy) in enumerate(((-1, -1), (1, -1), (-1, 1), (1, 1))):
        m.box(f'Upright_{i}', sx * (w / 2 - .03), sy * (d / 2 - .03), base - .06, .06, .06, h - base + .06, o.f or c)
    if o.back:
        m.box('Back', 0, d / 2 - .025, base, w * .95, .04, h - base, o.back)
    cols = max(1, round(w / .45))
    goods = (o.goods or 'crate').split('+')
    gap = (h - base) / tiers
    for t in range(tiers):
        z = base + gap * t
        m.box(f'Shelf_{t}', 0, 0, z, w, d, .05, c)
        for i, x in enumerate(rows(cols, w * .9)):
            if goods[0] != 'none':
                _goods(m, goods[(t + i) % len(goods)], x, 0, z + .05, w * .9 / cols * .9, d * .8, gap - .07, i + t)
    if o.cap:
        m.box('Crown', 0, 0, h - .05, w * 1.02, d, .08, o.cap)
    if o.cage:
        for x in rows(max(3, round(w / .16)), w * .94):
            m.box('CageBar', x, -d / 2 + .01, base, .02, .02, h - base, 'steel', soft=0)
        m.box('Padlock', w * .2, -d / 2 - .01, h * .5, .07, .05, .09, 'gold')


def lockers(m, w, d, h, o):
    count = int(o.n or 3)
    m.box('Plinth', 0, 0, 0, w * .96, d * .9, .08, 'charcoal')
    m.box('Body', 0, .01, .08, w, d - .04, h - .08, 'slate')
    tiers = int(o.tiers or 1)
    for i, x in enumerate(rows(count, w * .96)):
        for t in range(tiers):
            zh = (h - .16) / tiers
            z = .12 + zh * t
            m.box(f'Door_{i}_{t}', x, -d / 2 + .02, z, w * .96 / count - .03, .05, zh - .03,
                  (o.c or 'teal', o.a or 'mint')[(i + t) % 2])
            m.box('Latch', x + w * .3 / count, -d / 2 - .015, z + zh * .45, .03, .03, .08, 'gold')
            if tiers == 1:
                for v in range(3):
                    m.box('Vent', x, -d / 2 - .008, h * .82 + v * .035, w * .4 / count, .012, .015, 'charcoal', soft=0)


# --- tables and seats --------------------------------------------------------

def table(m, w, d, h, o):
    c, legs = o.c or 'oak', o.f or 'walnut'
    if o.cloth:
        if o.round:
            m.post('Cloth', 0, 0, .04, w * .44, h - .08, 'white', top=1.02, sides=10)
            m.post('Tabletop', 0, 0, h - .06, w / 2, .06, 'white', sides=10)
            m.post('Overlay', 0, 0, h - .05, w * .36, .06, o.c or 'coral', sides=10)
        else:
            m.box('Cloth', 0, 0, .04, w * .95, d * .93, h - .08, 'white')
            m.box('Tabletop', 0, 0, h - .06, w, d, .06, 'white')
            m.box('Overlay', 0, 0, h - .05, w * .3, d * 1.01, .06, o.c or 'coral')
        return _setting(m, w, d, h, o)
    if o.round:
        m.post('Tabletop', 0, 0, h - .07, w / 2, .07, c, sides=10)
        m.post('Pedestal', 0, 0, .05, .07, h - .10, legs)
        m.post('Base', 0, 0, 0, w * .28, .06, legs)
    else:
        m.box('Tabletop', 0, 0, h - .07, w, d, .07, c)
        if o.panel:
            for sx in (-1, 1):
                m.box('TablePanel', sx * (w / 2 - .14), 0, 0, .10, d * .8, h - .06, legs)
            m.box('TableBeam', 0, 0, h * .32, w - .3, .06, .12, legs)
        else:
            m.legs(w, d, h - .06, .08, legs, 'TableLeg', top=1)
            m.box('Apron', 0, 0, h - .14, w * .86, d * .80, .08, legs)
        if o.shelf:
            m.box('LowerShelf', 0, 0, h * .28, w * .84, d * .76, .05, c)
    _setting(m, w, d, h, o)


def _setting(m, w, d, h, o):
    if o.set:
        n = int(o.set)
        if o.round:
            import math
            spots = [(math.cos(a) * w * .33, math.sin(a) * w * .33) for a in (2 * math.pi * i / n for i in range(n))]
        else:
            side = max(1, n // 2)
            spots = [(x, sy * d * .28) for sy in (-1, 1) for x in rows(side, w * .9)]
        for x, y in spots[:n]:
            m.post('Plate', x, y, h, .10, .018, 'white')
            m.post('Napkin', x, y, h + .018, .04, .03, o.a or 'coral', top=.3, sides=4)
    if o.on == 'flowers':
        m.post('Vase', 0, 0, h, .045, .10, 'sky', top=.8)
        for i, (x, y) in enumerate(((-.04, 0), (.04, .02), (0, -.03))):
            m.blob('Flower', x, y, h + .15, .04, .04, .04, ('coral', 'mustard', 'pink')[i], 0)
    elif o.on == 'magazines':
        for i, c in enumerate(('coral', 'teal')):
            m.box('Magazine', -w * .15 + i * .05, i * .03, h + i * .022, .22, .28, .022, c, rot=(0, 0, 8 - i * 20))
    elif o.on == 'chess':
        m.box('Board', 0, 0, h, .44, .44, .03, 'dark')
        for i in range(8):
            m.box('Square', -.15 + (i % 4) * .10, -.10 + (i // 4) * .20, h + .012, .09, .09, .022, 'cream', soft=0)
            m.post('Piece', -.15 + (i % 4) * .10, -.17 + (i // 4) * .34, h + .03, .025, .08, 'white' if i < 4 else 'black', top=.5)


def desk(m, w, d, h, o):
    c, body = o.c or 'oak', o.f or 'walnut'
    m.box('Desktop', 0, 0, h - .07, w, d, .07, c)
    if o.accessible:
        for sx in (-1, 1):
            m.box('DeskSide', sx * (w / 2 - .05), 0, 0, .08, d * .9, h - .06, body)
    else:
        pw = min(.42, w * .32)
        m.box('Drawers', w / 2 - pw / 2 - .03, .01, 0, pw, d * .88, h - .06, body)
        for j in range(3):
            z = .06 + (h - .16) / 3 * j
            m.box('DrawerFront', w / 2 - pw / 2 - .03, -d * .43, z, pw * .86, .04, (h - .16) / 3 - .025, c)
            _handle(m, w / 2 - pw / 2 - .03, -d * .43 - .03, z + (h - .16) / 6)
        m.box('DeskSide', -w / 2 + .06, 0, 0, .08, d * .88, h - .06, body)
        if o.exec:
            m.box('DrawersLeft', -w / 2 + pw / 2 + .03, .01, 0, pw, d * .88, h - .06, body)
    m.box('ModestyPanel', 0, d * .36, h * .35, w * .9, .05, h * .56, body)
    if o.on in ('pc', 'dual'):
        for x in ((0,) if o.on == 'pc' else (-.30, .30)):
            _screen(m, 'Monitor', x, d * .2, h + .10, .48, .30)
            m.box('MonitorStand', x, d * .2 + .03, h, .08, .08, .14, 'charcoal')
        m.box('Keyboard', 0, -d * .18, h, .36, .13, .025, 'white')
        m.box('Mouse', .27, -d * .18, h, .06, .09, .03, 'white')
    elif o.on == 'lamp':
        lamp(m, .22, .22, .36, o.at(-w * .34, d * .1, h))
        m.box('Notebook', w * .05, -d * .12, h, .22, .28, .025, 'coral', rot=(0, 0, 10))
    elif o.on == 'monitors':
        for i, x in enumerate(rows(3, w * .9)):
            _screen(m, f'Monitor{i}', x, d * .24, h + .06, w * .28, .26, color=('screen', 'mint', 'sky')[i])
        m.box('Keyboard', 0, -d * .18, h, .36, .13, .025, 'black')


def chair(m, w, d, h, o):
    c, f = o.c or 'teal', o.f or 'walnut'
    seat = .45
    if o.stool:
        seat = h if not o.back else h * .72
        m.post('Seat', 0, 0, seat - .09, w * .46, .09, c)
        if o.f == 'gold':
            m.post('Column', 0, 0, .04, .04, seat - .12, f)
            m.post('Base', 0, 0, 0, w * .38, .05, f)
            m.post('FootRing', 0, 0, seat * .3, w * .28, .03, f)
        else:
            m.legs(w * .85, d * .85, seat - .08, .055, f)
            m.box('FootRail', 0, -d * .3, seat * .3, w * .6, .04, .05, f)
            m.box('FootRail', 0, d * .3, seat * .3, w * .6, .04, .05, f)
        if o.back:
            m.box('Backrest', 0, d * .38, seat + .02, w * .8, .07, h - seat - .02, c)
        return
    if o.office:
        m.post('Column', 0, 0, .08, .04, seat - .14, 'charcoal')
        for a in (0, 60, 120):
            m.box('StarBase', 0, 0, .05, w * .95, .07, .05, 'charcoal', rot=(0, 0, a))
        m.box('Seat', 0, 0, seat - .08, w * .9, d * .86, .11, c)
        m.box('Backrest', 0, d * .40, seat + .10, w * .84, .09, h - seat - .10, c, rot=(-5, 0, 0))
        m.box('BackSpine', 0, d * .44, seat - .06, .08, .05, .3, 'charcoal')
        for sx in (-1, 1):
            m.box('ArmPad', sx * w * .46, -.02, seat + .16, .06, d * .5, .045, 'charcoal')
            m.box('ArmPost', sx * w * .46, 0, seat - .04, .04, .05, .2, 'charcoal')
        return
    m.legs(w * .94, d * .94, seat - .06, .06, f, 'ChairLeg', inset=.02)
    m.box('Seat', 0, -.01, seat - .08, w * .94, d * .9, .10, c)
    for sx in (-1, 1):
        m.box('BackPost', sx * (w / 2 - .05), d * .42, seat, .055, .055, h - seat - .02, f)
    if o.slats:
        for z in (seat + .14, seat + .30, h - .12):
            m.box('BackSlat', 0, d * .42, z, w * .84, .04, .09, c)
    else:
        m.box('Backrest', 0, d * .40, seat + .10, w * .88, .08, h - seat - .10, c)
    if o.band:
        m.box('BackBand', 0, d * .40, h - .17, w * .9, .09, .06, o.band)


def sofa(m, w, d, h, o):
    """Armchairs, sofas, banquettes and beds that fold out of them."""
    c, f = o.c or 'teal', o.f or 'walnut'
    seats = int(o.n or 1)
    arm = 0 if o.armless else min(.17, w * .19)
    deck, back = .40, .20
    m.legs(w * .96, d * .94, .10, .08, f, 'SofaLeg')
    m.box('SofaBase', 0, 0, .09, w, d, deck - .20, c)
    inner = w - arm * 2
    for i, x in enumerate(rows(seats, inner)):
        m.box(f'SeatCushion_{i}', x, -back * .5 + .01, deck - .13, inner / seats - .012, d - back, .18, o.a or c)
        m.box(f'BackCushion_{i}', x, d / 2 - back - .01, deck + .04, inner / seats - .02, .15, h - deck - .12, o.a or c, rot=(-8, 0, 0))
    m.box('SofaBack', 0, d / 2 - back / 2, .10, w, back, h - .10, c, top=(1, .8))
    for sx in ((-1, 1) if arm else ()):
        m.box('Armrest', sx * (w / 2 - arm / 2), -.01, .10, arm, d - .02, h * .56, c)
        if o.wing:
            m.box('Wing', sx * (w / 2 - .07), d * .16, h * .56, .13, d * .48, h * .40, c, top=(1, .7))
    if o.tuft:
        for x in rows(max(2, seats * 2), inner * .9):
            m.blob('Button', x, d / 2 - back - .115, h * .70, .02, .02, .02, 'gold', 0)
    if seats > 1 and not o.armless:
        m.box('ThrowPillow', -inner * .36, 0, deck + .06, .32, .13, .30, 'mustard' if c != 'mustard' else 'cream', rot=(-18, 0, 12))
        m.box('ThrowPillow', inner * .36, 0, deck + .06, .32, .13, .30, 'cream', rot=(-18, 0, -12))
    if o.bedding:
        m.box('Blanket', 0, -d * .20, deck + .05, inner * .5, d * .56, .05, 'white')


def curved(m, w, d, h, o):
    import math
    for i, a in enumerate((-50, -17, 17, 50)):
        r = math.radians(a)
        x, y = math.sin(r) * w * .56, (1 - math.cos(r)) * -w * .60 + d * .18
        m.box(f'SofaBase_{i}', x, y, .08, w * .33, d * .62, .32, o.c or 'coral', rot=(0, 0, -a))
        m.box(f'SofaBack_{i}', x + math.sin(r) * .26, y + math.cos(r) * .26, .08, w * .37, .18, h - .08, o.c or 'coral', rot=(0, 0, -a))
        m.box(f'SeatCushion_{i}', x, y - .04, .38, w * .29, d * .5, .10, 'cream', rot=(0, 0, -a))


def corner_sofa(m, w, d, h, o):
    c = o.c or 'burgundy'
    for name, x, y, bw, bd in (('Long', 0, d / 2 - .32, w, .62), ('Short', -w / 2 + .31, -.32, .62, d - .64)):
        m.box('SofaBase' + name, x, y, .04, bw, bd, .32, 'walnut')
        m.box('SeatCushion' + name, x, y, .34, bw * .97, bd * .97, .13, c)
    m.box('SofaBackLong', 0, d / 2 - .08, .10, w, .17, h - .10, c)
    m.box('SofaBackShort', -w / 2 + .08, 0, .10, .17, d, h - .10, c)
    for x in rows(4, w * .85, .08):
        m.box('BackPad', x, d / 2 - .18, h * .52, w * .19, .06, h * .38, 'coral')


def lounger(m, w, d, h, o):
    c, f = o.c or 'white', o.f or 'oak'
    name = o.name or 'LoungerFrame'
    deck = .32
    for sx in (-1, 1):
        m.box(name if sx < 0 else name + 'Right', sx * (w / 2 - .05), 0, deck - .08, .08, d, .09, f)
    m.legs(w, d * .86, deck - .06, .08, f, inset=.01)
    m.box('SeatPad', 0, -d * .16, deck, w * .88, d * .62, .12, c)
    m.box('BackPad', 0, d * .30, deck + .08, w * .88, d * .46, .12, c, rot=(38, 0, 0))
    m.box('HeadPillow', 0, d * .415, deck + .30, w * .62, .16, .11, o.a or 'coral', rot=(38, 0, 0))
    m.box('TowelRoll', 0, -d * .38, deck + .12, w * .5, .16, .10, o.a or 'coral')


def bench(m, w, d, h, o):
    c, f = o.c or 'teal', o.f or 'walnut'
    seat = min(h, .46)
    if o.slats:
        for y in rows(3, d * .95):
            m.box('SeatSlat', 0, y, seat - .06, w, d * .27, .06, c)
    else:
        m.box('Seat', 0, 0, seat - .13, w, d, .13, c)
        m.box('SeatRail', 0, 0, seat - .19, w * .94, d * .88, .07, f)
    for sx in (-1, 1):
        m.box('BenchLeg', sx * w * .40, 0, 0, .10, d * .84, seat - .10, f)
    if h > .7:
        for sx in (-1, 1):
            m.box('BackPost', sx * w * .40, d * .44, seat - .1, .08, .07, h - seat + .08, f)
        if o.slats:
            for z in (seat + .12, h - .16):
                m.box('BackSlat', 0, d * .40, z, w, .05, .13, c)
        else:
            m.box('Backrest', 0, d * .38, seat + .08, w, .11, h - seat - .08, c)
    if o.tiers:
        m.box('UpperSeat', 0, d * .26, h * .72, w, d * .48, .07, c)
        for sx in (-1, 0, 1):
            m.box('UpperLeg', sx * w * .42, d * .3, 0, .09, d * .36, h * .74, f)
        m.box('Backrest', 0, d * .48, h * .86, w, .05, h * .14, c)


# --- lights ------------------------------------------------------------------

def lamp(m, w, d, h, o):
    x, y, z = o.x or 0, o.y or 0, o.z or 0
    c, f = o.c or 'glow', o.f or 'gold'
    r = w / 2
    m.post('LampBase', x, y, z, r * .62, h * (.05 if h > 1 else .10), f)
    if h > 1:
        m.post('LampPole', x, y, z + .04, .025, h * .8, f)
        m.post('LampShade', x, y, z + h - .34, r, .34, c, top=.72)
        m.post('ShadeTrim', x, y, z + h - .35, r * 1.02, .035, f)
    else:
        m.blob('LampBody', x, y, z + h * .30, r * .52, r * .52, h * .24, o.a or 'teal')
        m.post('LampNeck', x, y, z + h * .45, .02, h * .2, f)
        m.post('LampShade', x, y, z + h * .56, r, h * .44, c, top=.70)


def sconce(m, w, d, h, o):
    m.box('WallPlate', 0, d / 2 - .02, h * .15, w * .5, .04, h * .6, 'gold')
    m.box('Arm', 0, d * .15, h * .30, .04, d * .5, .04, 'gold')
    m.post('LampShade', 0, -d * .05, h * .38, w * .5, h * .5, 'glow', top=.7)
    m.blob('Finial', 0, -d * .05, h * .30, .04, .04, .05, 'gold', 0)


def chandelier(m, w, d, h, o):
    import math
    m.post('CeilingRose', 0, 0, h - .06, w * .16, .06, 'gold')
    m.post('Chain', 0, 0, h * .55, .025, h * .42, 'gold')
    m.blob('Hub', 0, 0, h * .42, w * .13, w * .13, h * .15, 'gold')
    for i in range(8):
        a = i * math.pi / 4
        x, y = math.cos(a) * w * .40, math.sin(a) * w * .40
        if i < 4:
            m.box('Arm', 0, 0, h * .36, w * .8, .035, .045, 'gold', rot=(0, 0, i * 45))
        m.post('Candle', x, y, h * .38, .03, h * .12, 'white')
        m.blob('Flame', x, y, h * .57, .045, .045, .07, 'glow', 0)
        m.blob('Crystal', x, y, h * .27, .035, .035, .06, 'sky', 0)
    m.blob('DropCrystal', 0, 0, h * .14, .07, .07, h * .13, 'sky', 0)


# --- counters and food service ------------------------------------------------

def counter(m, w, d, h, o):
    """Desks and bars people stand at: a worktop with a raised guest side."""
    c, top = o.c or 'teal', o.top or 'cream'
    m.box('Kick', 0, .02, 0, w * .96, d * .86, .09, 'dark')
    if o.accessible:
        m.box('CounterBody', -w * .18, 0, .08, w * .62, d * .9, h - .14, c)
        m.box('CounterLow', w * .32, 0, .08, w * .34, d * .7, h * .56, c)
        m.box('CounterLowTop', w * .32, 0, h * .66, w * .36, d, .06, top)
        m.box('Worktop', -w * .18, 0, h - .07, w * .64, d, .07, top)
        span, mid = w * .62, -w * .18
    else:
        m.box('CounterBody', 0, .02, .08, w * .97, d * .88, h - .14, c)
        m.box('Worktop', 0, 0, h - .07, w, d, .07, top)
        span, mid = w, 0
    for i, x in enumerate(rows(max(2, round(span / .5)), span * .94, mid)):
        m.box(f'FrontPanel_{i}', x, -d * .44, .16, span * .94 / max(2, round(span / .5)) - .05, .05, h - .34, o.a or 'wood')
    m.box('FrontTrim', mid, -d * .455, h - .15, span * .97, .04, .05, 'gold')
    if o.ledge:
        m.box('GuestLedge', mid, -d * .30, h, span * .98, d * .40, .16, o.a or 'wood')
        m.box('GuestLedgeTop', mid, -d * .30, h + .15, span, d * .46, .05, top)
    if o.foot:
        m.post('FootRail', 0, -d * .53, .20, .025, w * .92, 'gold', axis='x')
    ON.get(o.on, lambda *a: None)(m, w, d, h, o)


def _on_reception(m, w, d, h, o):
    m.post('Bell', w * .32, -d * .30, h + .20, .055, .04, 'gold', top=.6)
    m.blob('BellKnob', w * .32, -d * .30, h + .25, .015, .015, .015, 'gold', 0)
    for x in ((0,) if w < 2 else (-w * .22, w * .22)):
        _screen(m, 'Monitor', x, d * .22, h + .08, .42, .28)
        m.box('MonitorStand', x, d * .25, h, .08, .08, .12, 'charcoal')
    m.box('KeyRack', -w * .36, d * .1, h, .16, .12, .14, 'walnut')


def _on_taps(m, w, d, h, o):
    m.box('TapBar', w * .1, .05, h + .22, .42, .08, .08, 'gold')
    m.post('TapColumn', w * .1, .05, h, .05, .24, 'gold')
    for i, x in enumerate((-.13, 0, .13)):
        m.box('TapHandle', w * .1 + x, .0, h + .28, .035, .035, .14, ('coral', 'mustard', 'teal')[i])
    for x in (-w * .34, -w * .24):
        m.post('Glass', x, -.08, h, .035, .12, 'sky', top=1.2)


def _on_buffet(m, w, d, h, o):
    for i, x in enumerate(rows(max(2, round(w / .42)), w * .92)):
        cell = w * .92 / max(2, round(w / .42))
        m.box('Well', x, 0, h - .01, cell * .86, d * .62, .04, 'steel')
        for k, fx in enumerate(rows(3, cell * .7, x)):
            m.blob('Food', fx, 0, h + .05, cell * .13, d * .22, .05,
                   ('orange', 'green', 'red', 'mustard')[i % 4] if o.food != 'cold' else ('green', 'pink', 'sky')[(i + k) % 3], square=.7)
    if o.lamps:
        m.box('HeatBar', 0, d * .1, h + .42, w * .94, .10, .07, 'steel')
        for sx in (-1, 1):
            m.box('HeatPost', sx * w * .46, d * .1, h, .05, .05, .46, 'steel')
        for x in rows(3, w * .8):
            m.post('HeatLamp', x, d * .1, h + .34, .07, .09, 'coral', top=.6)


def _on_glass(m, w, d, h, o):
    guard(m, w * .96, d * .5, .42, o.at(0, -d * .1, h))
    _on_buffet(m, w, d, h, o)


def _on_sink(m, w, d, h, o):
    bays = int(o.n or 1)
    for x in rows(bays, w * .88):
        bw = min(w * .88 / bays * .86, .5)
        m.box('SinkRim', x, -.03, h - .01, bw, d * .60, .03, 'steel')
        m.box('SinkBowl', x, -.03, h + .01, bw * .82, d * .46, .02, 'water')
        m.box('TapPost', x, d * .33, h, .05, .05, .26, 'steel')
        m.box('TapSpout', x, d * .20, h + .23, .045, d * .28, .045, 'steel')


def _on_prep(m, w, d, h, o):
    m.box('ChoppingBoard', -w * .22, -.05, h, .36, .24, .03, 'oak')
    m.box('Knife', -w * .10, -.05, h + .03, .03, .20, .015, 'steel', soft=0)
    m.blob('Tomato', -w * .27, -.05, h + .07, .045, .045, .04, 'red')
    m.blob('Lettuce', w * .12, 0, h + .07, .09, .09, .075, 'green')
    m.post('Pot', w * .34, .02, h, .12, .16, 'steel')
    m.post('PotLid', w * .34, .02, h + .16, .125, .025, 'coral')


def _on_cocktail(m, w, d, h, o):
    for i, x in enumerate(rows(5, w * .55, w * .15)):
        _goods(m, 'bottle', x, .12, h, .12, .1, .36, i)
    m.post('Shaker', -w * .3, -.05, h, .045, .18, 'steel', top=.75)
    m.box('Limes', -w * .15, -.08, h, .18, .12, .05, 'green')


def _on_cafe(m, w, d, h, o):
    coffee(m, .46, .38, .42, o.at(-w * .24, .05, h))
    m.box('CakeCase', w * .22, 0, h, w * .40, d * .56, .28, 'glass')
    for i, x in enumerate(rows(2, w * .34, w * .22)):
        _goods(m, 'cake', x, 0, h + .01, w * .16, d * .5, .26, i)


def _on_dishes(m, w, d, h, o):
    for i, x in enumerate(rows(3, w * .8)):
        _goods(m, 'plates', x, .02, h, w * .24, d * .6, .30, i)


def _on_pass(m, w, d, h, o):
    m.box('PassShelf', 0, .05, h + .42, w * .96, d * .5, .05, 'steel')
    for sx in (-1, 1):
        m.box('PassPost', sx * w * .45, .05, h, .05, .05, .44, 'steel')
    for i, x in enumerate(rows(3, w * .7)):
        m.post('Plate', x, -.02, h, .11, .02, 'white')
        m.blob('Meal', x, -.02, h + .05, .06, .06, .035, ('orange', 'green', 'coral')[i])
        m.post('HeatLamp', x, .02, h + .34, .06, .09, 'coral', top=.6)


def _on_linen(m, w, d, h, o):
    for i, x in enumerate(rows(4, w * .84)):
        _goods(m, 'linen', x, .02, h, w * .18, d * .6, .30, i)


def _on_book(m, w, d, h, o):
    m.box('GuestBook', 0, -d * .06, h, .34, .26, .035, 'white', rot=(-14, 0, 0))
    m.box('BookSpine', 0, -d * .06, h + .005, .03, .27, .04, 'burgundy', rot=(-14, 0, 0))


ON = {'reception': _on_reception, 'taps': _on_taps, 'buffet': _on_buffet, 'glass': _on_glass, 'sink': _on_sink,
      'prep': _on_prep, 'cocktail': _on_cocktail, 'cafe': _on_cafe, 'dishes': _on_dishes, 'pass': _on_pass,
      'book': _on_book, 'linen': _on_linen}


def corner_counter(m, w, d, h, o):
    c, top = o.c or 'teal', o.top or 'cream'
    t = .62
    for name, x, y, bw, bd in (('Front', 0, -d / 2 + t / 2, w, t), ('Side', w / 2 - t / 2, t / 2, t, d - t)):
        m.box('Kick' + name, x, y, 0, bw * .95, bd * .95, .09, 'dark')
        m.box('Body' + name, x, y, .08, bw * .97, bd * .97, h - .14, c)
        m.box('Worktop' + name, x, y, h - .07, bw, bd, .07, top)
    for x in rows(3, w * .92):
        m.box('FrontPanel', x, -d / 2 + .02, .16, w * .27, .05, h - .34, o.a or 'wood')
    m.box('FrontTrim', 0, -d / 2 + .01, h - .15, w * .96, .04, .05, 'gold')
    for i, x in enumerate(rows(3, w * .5, -w * .1)):
        if o.on == 'reception':
            if i == 1:
                _screen(m, 'Monitor', -w * .1, -d / 2 + .40, h + .08, .42, .28)
        else:
            _goods(m, 'bottle', x, -d / 2 + .42, h, .20, .1, .34, i)


def guard(m, w, d, h, o):
    x, y, z = o.x or 0, o.y or 0, o.z or 0
    for sx in (-1, 1):
        m.box('GuardPost', x + sx * (w / 2 - .03), y, z, .05, .05, h, 'steel')
    m.box('GlassFront', x, y - .02, z + h * .30, w * .94, .03, h * .62, 'glass', rot=(-14, 0, 0))
    m.box('GlassTop', x, y + .04, z + h - .04, w, max(.16, d * .6), .035, 'glass')


def dispenser(m, w, d, h, o):
    """Cereal, juice and drink towers: coloured hoppers over a tray."""
    c, n = o.c or 'cream', int(o.n or 3)
    low = o.low or 0
    m.box('Base', 0, 0, 0, w, d, h * .10 if not low else h * .55, 'wood' if low else 'steel')
    z = h * .10 if not low else h * .55
    m.box('Back', 0, d * .36, z, w * .92, d * .2, h - z, c)
    m.box('DripTray', 0, -d * .12, z, w * .86, d * .5, .03, 'steel')
    for i, x in enumerate(rows(n, w * .88)):
        r = w * .88 / n * .40
        colour = (('mustard', 'walnut', 'coral') if o.kind != 'juice' else ('orange', 'red', 'green'))[i % 3]
        m.post('Hopper', x, d * .02, z + (h - z) * .48, r, (h - z) * .46, colour)
        m.post('HopperLid', x, d * .02, h - .035, r * 1.08, .035, 'white')
        m.box('Spout', x, -d * .06, z + (h - z) * .36, r * .6, .08, (h - z) * .12, 'charcoal')
        if o.kind == 'juice':
            m.post('Glass', x, -d * .16, z + .03, .032, (h - z) * .2, 'sky', top=1.2)


def coffee(m, w, d, h, o):
    x, y, z = o.x or 0, o.y or 0, o.z or 0
    m.box('Machine', x, y + d * .06, z, w, d * .8, h * .22, 'charcoal')
    m.box('MachineBack', x, y + d * .22, z + h * .2, w, d * .46, h * .5, o.c or 'coral')
    m.box('MachineHead', x, y, z + h * .64, w, d * .9, h * .30, o.c or 'coral')
    m.box('CupRail', x, y, z + h * .94, w * .92, d * .8, h * .06, 'steel')
    for i, gx in enumerate((-.24, .24)):
        m.post('Spout', x + gx * w, y - d * .24, z + h * .50, w * .05, h * .15, 'steel')
        m.post('Cup', x + gx * w, y - d * .22, z + h * .22, w * .08, h * .16, 'white', top=1.15)
    m.box('Dial', x, y - d * .46, z + h * .74, w * .4, .02, h * .1, 'screen', soft=.003)


def urn(m, w, d, h, o):
    z = h * .55
    m.box('Table', 0, 0, 0, w, d, z, 'wood')
    m.post('UrnFoot', 0, 0, z, w * .26, .05, 'charcoal')
    m.post('Urn', 0, 0, z + .05, w * .32, (h - z) * .7, o.c or 'steel')
    m.post('UrnLid', 0, 0, z + .05 + (h - z) * .7, w * .32, (h - z) * .12, 'steel', top=.5)
    m.blob('UrnKnob', 0, 0, h - .025, .03, .03, .025, 'coral', 0)
    m.box('Tap', 0, -w * .36, z + .12, .05, .10, .05, 'charcoal')


def display_case(m, w, d, h, o):
    m.box('CaseBase', 0, 0, 0, w, d, h * .42, o.c or 'wood')
    m.box('BaseTrim', 0, -d / 2 + .01, h * .34, w * .98, .03, .05, 'gold')
    m.box('CaseTop', 0, 0, h - .06, w, d, .06, o.c or 'wood')
    for t in range(2):
        z = h * .42 + (h * .5) * t / 2
        if t:
            m.box('GlassShelf', 0, 0, z, w * .94, d * .8, .025, 'steel')
        for i, x in enumerate(rows(3, w * .9)):
            _goods(m, o.goods or 'cake', x, 0, z + .025, w * .28, d * .7, h * .22, i + t)
    m.box('GlassFront', 0, -d / 2 + .02, h * .42, w * .98, .03, h * .53, 'glass')
    for sx in (-1, 1):
        m.box('GlassSide', sx * (w / 2 - .02), 0, h * .42, .03, d * .94, h * .53, 'glass')


def machine(m, w, d, h, o):
    """Appliances: washers, ovens, ranges, dishwashers."""
    c = o.c or 'white'
    m.box('Feet', 0, 0, 0, w * .92, d * .9, .06, 'charcoal')
    m.box('Body', 0, .02, .05, w, d - .06, h - .05, c)
    y = -d / 2 + .04
    if o.kind == 'drum':
        r = min(w, h) * .30
        m.box('ControlPanel', 0, y, h * .82, w * .94, .05, h * .14, o.a or 'teal')
        m.post('DoorRing', 0, y - .01, h * .44, r, .08, 'steel', axis='y')
        m.post('DoorGlass', 0, y - .04, h * .44, r * .72, .07, 'water' if not o.dry else 'mustard', axis='y')
        for i, x in enumerate((-.3, -.16)):
            m.post('Knob', x * w, y - .03, h * .89, .03, .04, ('coral', 'white')[i], axis='y')
        m.box('Display', w * .2, y - .03, h * .86, w * .26, .02, h * .06, 'screen', soft=.004)
        return
    m.box('ControlPanel', 0, y, h * .82, w * .96, .05, h * .12, 'charcoal')
    for i, x in enumerate(rows(4, w * .8)):
        m.post('Knob', x, y - .035, h * .88, .028, .04, ('coral', 'mustard')[i % 2], axis='y')
    m.box('OvenDoor', 0, y - .005, h * .16, w * .88, .05, h * .58, 'steel')
    m.box('OvenGlass', 0, y - .03, h * .26, w * .66, .03, h * .32, 'black' if o.kind != 'oven' else 'orange')
    m.box('OvenHandle', 0, y - .06, h * .66, w * .7, .035, .035, 'charcoal')
    if o.kind == 'range':
        for i, (sx, sy) in enumerate(((-1, -1), (1, -1), (-1, 1), (1, 1))):
            m.post('Burner', sx * w * .23, sy * d * .20, h, .10, .02, 'black')
            m.post('Flame', sx * w * .23, sy * d * .20, h + .02, .05, .012, 'blue')
        m.post('Pan', -w * .23, d * .20, h + .03, .12, .06, 'charcoal', top=1.1)
        m.box('Splash', 0, d / 2 - .04, h, w, .04, .16, 'steel')
    elif o.kind == 'griddle':
        m.box('Plate', 0, -.01, h, w * .9, d * .76, .035, 'charcoal')
        for x in rows(3, w * .7):
            m.post('Pancake', x, 0, h + .035, .07, .02, 'mustard')
        m.box('Splash', 0, d / 2 - .04, h, w, .04, .14, 'steel')
    elif o.kind == 'fryer':
        for x in rows(2, w * .84):
            m.box('OilWell', x, 0, h, w * .36, d * .6, .02, 'mustard')
            m.box('Basket', x, .02, h + .02, w * .28, d * .4, .10, 'steel')
            m.box('BasketGrip', x, -d * .34, h + .09, .04, d * .30, .03, 'black')
    elif o.kind == 'washer':
        m.box('Hood', 0, .02, h, w * .9, d * .8, .30, 'steel')
        m.box('HoodHandle', 0, -d * .42, h + .08, w * .6, .04, .04, 'charcoal')


def fridge(m, w, d, h, o):
    m.box('Feet', 0, 0, 0, w * .9, d * .86, .06, 'charcoal')
    m.box('Body', 0, .02, .05, w, d - .06, h - .05, o.c or 'steel')
    n = 2 if w > .7 and h > 1.4 else 1
    for i, x in enumerate(rows(n, w * .96)):
        m.box(f'Door_{i}', x, -d / 2 + .03, .12, w * .96 / n - .02, .07, h - .22, 'glass' if o.glass else (o.a or 'white'))
        side = 1 if i == 0 and n > 1 else -1
        m.box('Handle', x + side * w * .38 / n, -d / 2 - .02, h * .40, .035, .04, h * .22, 'gold' if o.glass else 'charcoal')
        if o.glass:
            for t in range(4):
                _goods(m, o.goods or 'bottle', x, -d * .22, .16 + (h - .3) * t / 4, w * .85 / n, .2, h * .16, i + t)
    m.box('Display', 0, -d / 2 - .01, h - .085, .16, .02, .05, 'coral' if o.freezer else 'mint', soft=.004)


def rack_bottles(m, w, d, h, o):
    m.box('SideL', -w / 2 + .03, 0, 0, .06, d, h, 'walnut')
    m.box('SideR', w / 2 - .03, 0, 0, .06, d, h, 'walnut')
    m.box('Top', 0, 0, h - .06, w, d, .06, 'walnut')
    m.box('Back', 0, d / 2 - .02, 0, w * .96, .03, h, 'dark')
    tiers = max(2, round(h / .28))
    for t in range(tiers):
        z = .04 + (h - .12) * t / tiers
        m.box('Rail', 0, 0, z, w * .92, d * .9, .035, 'wood')
        for i, x in enumerate(rows(max(2, round(w / .2)), w * .84)):
            m.post('Wine', x, -.01, z + .10, .05, d * .82, ('burgundy', 'forest', 'mustard')[(i + t) % 3], axis='y')
            m.post('Cork', x, -d * .46, z + .10, .022, .06, 'sand', axis='y')


def small(m, w, d, h, o):
    """Table-top props too small to need their own furniture."""
    PROPS[o.kind](m, w, d, h, o)


def _cup(m, w, d, h, o):
    m.post('Saucer', 0, 0, 0, w * .5, h * .14, 'white')
    m.post('Cup', -.0, 0, h * .14, w * .28, h * .8, o.c or 'coral', top=1.2)
    m.post('Coffee', 0, 0, h * .9, w * .27, h * .07, 'walnut', soft=0)
    m.box('Handle', w * .36, 0, h * .36, w * .12, .018, h * .38, o.c or 'coral', soft=.004)


def _tumbler(m, w, d, h, o):
    m.post('Glass', 0, 0, 0, w * .42, h, 'glass', top=1.18)
    m.post('Water', 0, 0, .008, w * .34, h * .66, 'water', top=1.1, soft=0)


def _wineglass(m, w, d, h, o):
    m.post('Foot', 0, 0, 0, w * .42, h * .06, 'sky')
    m.post('Stem', 0, 0, h * .05, w * .07, h * .42, 'sky')
    m.post('Bowl', 0, 0, h * .45, w * .30, h * .55, 'glass', top=1.3)
    m.post('Wine', 0, 0, h * .48, w * .26, h * .26, 'burgundy', top=1.15, soft=0)


def _bowl(m, w, d, h, o):
    m.post('Bowl', 0, 0, 0, w * .30, h * .62, 'teal', top=1.6)
    for i, (x, y, c) in enumerate(((-.2, 0, 'red'), (.16, .12, 'orange'), (.05, -.2, 'green'), (0, .06, 'mustard'))):
        m.blob('Fruit', x * w, y * w, h * (.72 if i < 3 else .86), w * .16, w * .16, h * .24, c)


def _tray(m, w, d, h, o):
    m.box('Tray', 0, 0, 0, w, d, min(h, .035), o.c or 'wood')
    for sx in (-1, 1):
        m.box('TrayGrip', sx * (w / 2 - .02), 0, .02, .035, d * .5, .035, 'gold')
    if o.on == 'meal':
        m.post('ClocheBase', -w * .16, 0, .035, d * .34, .02, 'steel')
        m.post('Cloche', -w * .16, 0, .055, d * .31, h * .55, 'steel', top=.45)
        m.blob('ClocheKnob', -w * .16, 0, h * .55 + .075, .02, .02, .02, 'gold', 0)
        m.post('Cup', w * .26, d * .14, .035, .04, .08, 'coral', top=1.15)
        m.post('Vase', w * .28, -d * .18, .035, .025, .08, 'sky')
        m.blob('Flower', w * .28, -d * .18, .14, .035, .035, .035, 'pink', 0)
    elif o.on == 'soap':
        for i, x in enumerate(rows(4, w * .8)):
            c = ('mint', 'coral', 'sky', 'mustard')[i]
            m.post('Bottle', x, 0, .035, w * .07, (h - .04) * (.7 if i % 2 else .9), c)
            m.post('Cap', x, 0, .035 + (h - .04) * (.7 if i % 2 else .9), w * .045, .02, 'white')


def _phone(m, w, d, h, o):
    m.box('PhoneBase', 0, 0, 0, w, d, h * .5, o.c or 'cream', top=(.92, .7))
    m.box('Keypad', w * .12, -d * .08, h * .44, w * .4, d * .4, h * .1, 'charcoal')
    m.box('Handset', -w * .28, 0, h * .62, w * .22, d * .96, h * .22, o.c or 'cream')
    for sy in (-1, 1):
        m.box('HandsetEnd', -w * .28, sy * d * .36, h * .46, w * .26, d * .24, h * .3, o.c or 'cream')


def _alarm(m, w, d, h, o):
    m.box('ClockBody', 0, 0, .02, w, d, h * .82, o.c or 'coral')
    m.box('ClockFace', 0, -d / 2, h * .16, w * .8, .012, h * .5, 'cream', soft=.004)
    m.box('HandHour', 0, -d / 2 - .01, h * .40, .012, .01, h * .18, 'black', soft=0)
    m.box('HandMinute', w * .09, -d / 2 - .01, h * .39, w * .18, .01, .012, 'black', soft=0)
    for sx in (-1, 1):
        m.post('Foot', sx * w * .32, 0, 0, .018, .03, 'gold')
        m.post('BellCap', sx * w * .24, 0, h * .84, w * .13, h * .16, 'gold', top=.6)


def _books(m, w, d, h, o):
    n = 4
    for i in range(n):
        m.box(f'Book_{i}', (i % 2) * w * .04, 0, h * i / n, w * (1 - .05 * i), d * (1 - .04 * i), h / n * .96,
              (('coral', 'navy', 'mustard', 'teal') if not o.paper else ('sky', 'coral', 'white', 'mint'))[i],
              rot=(0, 0, (i % 2) * 8 - 4), soft=.006)


def _vase(m, w, d, h, o):
    m.post('VaseBase', 0, 0, 0, w * .28, h * .34, o.c or 'teal', top=1.75)
    m.post('VaseBody', 0, 0, h * .34, w * .49, h * .36, o.c or 'teal', top=.48)
    m.post('VaseNeck', 0, 0, h * .70, w * .23, h * .24, o.c or 'teal', top=1.1)
    m.post('VaseLip', 0, 0, h * .94, w * .30, h * .06, 'gold')


def _candles(m, w, d, h, o):
    m.box('Tray', 0, 0, 0, w, d, .025, 'gold')
    for i, x in enumerate(rows(3, w * .85)):
        tall = h * (.55, .80, .42)[i]
        m.post('Candle', x, 0, .025, min(w * .11, d * .42), tall, ('cream', 'coral', 'white')[i])
        m.blob('Flame', x, 0, tall + .06, .014, .014, .03, 'glow', 0)


def _basket(m, w, d, h, o):
    m.box('Basket', 0, 0, 0, w * .82, d * .82, h * .55, 'oak', top=1.18)
    m.box('BasketRim', 0, 0, h * .50, w, d, h * .10, 'wood')
    for i, x in enumerate(rows(4, w * .8)):
        m.blob('Bread', x, (i % 2 - .5) * d * .2, h * .74, w * .13, d * .28, h * .22, 'mustard' if i % 2 else 'wood', square=.8)


def _cloche(m, w, d, h, o):
    m.post('Plate', 0, 0, 0, w * .5, h * .10, 'steel', sides=10)
    m.post('Cloche', 0, 0, h * .10, w * .43, h * .42, 'steel', top=.86, sides=10)
    m.post('ClocheTop', 0, 0, h * .52, w * .37, h * .26, 'steel', top=.5, sides=10)
    m.blob('Knob', 0, 0, h * .88, w * .07, w * .07, h * .11, 'gold', 0)


def _plates(m, w, d, h, o):
    for i in range(6):
        m.post(f'Plate_{i}', 0, 0, h * i / 6, w * (.48 if i % 2 else .5), h / 6 * .9, 'white' if i % 2 else 'sky', sides=10)


def _caddy(m, w, d, h, o):
    m.box('Caddy', 0, 0, 0, w, d, h * .48, o.c or 'teal', top=1.04)
    m.box('Divider', 0, 0, h * .44, .02, d * .9, h * .46, 'wood')
    m.box('Grip', 0, 0, h * .88, w * .5, .035, h * .12, 'wood')
    kinds = {'cutlery': ('steel',) * 6, 'sauce': ('red', 'mustard', 'green', 'white'),
             'spray': ('coral', 'sky', 'mustard', 'mint')}[o.on or 'spray']
    for i, c in enumerate(kinds):
        x = rows(len(kinds) // 2, w * .84)[i // 2]
        y = (-1 if i % 2 else 1) * d * .24
        if o.on == 'cutlery':
            m.box('Cutlery', x, y, h * .3, .022, .012, h * .55, c, soft=0)
        else:
            m.post('Bottle', x, y, h * .22, min(w, d) * .13, h * .48, c)
            m.post('BottleTop', x, y, h * .70, min(w, d) * .06, h * .14, 'white')


def _holder(m, w, d, h, o):
    m.box('Stand', 0, 0, 0, w, d, h * .12, 'wood')
    m.box('Card', 0, 0, h * .1, w * .84, .015, h * .9, 'cream', soft=.004)
    if o.on == 'number':
        m.box('NumberStem', .0, -.012, h * .34, w * .12, .012, h * .46, 'coral', soft=0)
        m.box('NumberFlag', -w * .08, -.012, h * .68, w * .2, .012, h * .10, 'coral', soft=0)
    else:
        for k in range(4):
            m.box('MenuLine', 0, -.012, h * (.28 + .16 * k), w * (.6 if k < 3 else .4), .012, h * .06, 'coral' if k == 3 else 'slate', soft=0)


def _card(m, w, d, h, o):
    m.box('KeyCard', 0, 0, 0, w, d, h, 'teal', soft=.0012)
    m.box('CardStripe', 0, d * .28, h * .5, w, d * .16, h * .6, 'gold', soft=0)


def _tissue(m, w, d, h, o):
    m.box('TissueBox', 0, 0, 0, w, d, h * .72, 'sky')
    m.post('Slot', 0, 0, h * .70, d * .26, h * .04, 'white')
    m.post('Tissue', 0, 0, h * .72, d * .20, h * .28, 'white', top=.3, sides=5)


def _keyboard(m, w, d, h, o):
    m.box('Keyboard', -w * .12, 0, 0, w * .74, d, h * .6, 'white', top=(.98, .9))
    for t in range(3):
        m.box('KeyRow', -w * .12, d * (.26 - .26 * t), h * .5, w * .66, d * .2, h * .35, 'slate' if t < 2 else 'coral')
    m.box('Mouse', w * .40, 0, 0, w * .13, d * .7, h, 'white', top=.8)


def _bathscale(m, w, d, h, o):
    m.box('Platform', 0, 0, 0, w, d, h, 'mint')
    m.box('Dial', 0, d * .28, h * .9, w * .4, d * .22, h * .3, 'screen')
    for sx in (-1, 1):
        m.box('Grip', sx * w * .22, -d * .1, h * .9, w * .26, d * .5, h * .2, 'white')


PROPS = {'cup': _cup, 'tumbler': _tumbler, 'wineglass': _wineglass, 'bowl': _bowl, 'tray': _tray, 'phone': _phone,
         'alarm': _alarm, 'books': _books, 'vase': _vase, 'candles': _candles, 'basket': _basket, 'cloche': _cloche,
         'plates': _plates, 'caddy': _caddy, 'holder': _holder, 'card': _card, 'tissue': _tissue,
         'keyboard': _keyboard, 'scale': _bathscale}
