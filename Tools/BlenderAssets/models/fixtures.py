"""Bathroom, service, sport, garden, sign and luggage pieces."""
from __future__ import annotations

import math

from .furnishings import _goods, _screen, rows


# --- bathroom -------------------------------------------------------------------

def _tap(m, x, y, z, s=1.0):
    m.box('TapPost', x, y, z, .045 * s, .045 * s, .15 * s, 'gold')
    m.box('TapSpout', x, y - .055 * s, z + .13 * s, .04 * s, .15 * s, .035 * s, 'gold')


def vanity(m, w, d, h, o):
    c, n = o.c or 'teal', int(o.n or 1)
    top = h * .78 if h > .95 else h - .14
    if o.open:
        for sx in (-1, 1):
            m.box('Leg', sx * (w / 2 - .06), 0, 0, .08, d * .86, top - .06, c)
        m.box('Apron', 0, d * .1, top - .20, w * .9, d * .6, .14, c)
    else:
        m.box('Kick', 0, .03, 0, w * .92, d * .8, .08, 'dark')
        m.box('Cabinet', 0, .02, .07, w * .97, d * .88, top - .12, c)
        for i, x in enumerate(rows(n * 2, w * .92)):
            m.box('Door', x, -d * .43, .12, w * .92 / (n * 2) - .025, .045, top - .26, o.a or 'mint')
            m.box('Knob', x + (.12 if i % 2 == 0 else -.12) * w / n, -d * .43 - .035, top * .62, .03, .03, .09, 'gold')
    m.box('Counter', 0, 0, top - .06, w, d, .06, 'white')
    for x in rows(n, w):
        bw = min(.46, w / n * .6)
        if o.vessel:
            m.post('Basin', x, -.03, top, bw * .32, .13, 'white', top=1.4)
            m.post('Water', x, -.03, top + .115, bw * .38, .02, 'water')
        else:
            m.box('Basin', x, -.03, top - .005, bw, d * .62, .05, 'cream')
            m.box('Water', x, -.03, top + .03, bw * .8, d * .46, .022, 'water')
        _tap(m, x, d * .34, top)
    m.box('Backsplash', 0, d / 2 - .025, top, w, .05, h - top, 'mint' if c != 'mint' else 'white')
    m.post('Soap', w / 2 - .10, d * .2, top, .035, .12, 'coral')
    m.box('SoapTop', w / 2 - .10, d * .18, top + .12, .03, .07, .03, 'white')


def pedestal_sink(m, w, d, h, o):
    m.box('Foot', 0, .05, 0, w * .46, d * .6, .06, 'white')
    m.box('Pedestal', 0, .05, .05, w * .28, d * .42, h * .68, 'white', top=1.25)
    m.box('Basin', 0, 0, h * .72, w, d, h * .13, 'white', top=1)
    m.box('Water', 0, -.03, h * .84, w * .74, d * .55, .02, 'water')
    _tap(m, 0, d * .34, h * .85, .95)
    m.box('Soap', w * .36, d * .28, h * .85, .09, .06, .03, 'coral')


def toilet(m, w, d, h, o):
    x = 0
    bw = .42
    m.box('Foot', x, -.02, 0, .26, d * .62, .10, 'white')
    m.box('Bowl', x, -d * .10, .08, bw * .8, d * .72, .28, 'white', top=1.18)
    m.box('Seat', x, -d * .13, .355, bw, d * .72, .05, o.c or 'mint')
    m.box('Lid', x, d * .19, .40, bw * .94, .05, .36, o.c or 'mint', rot=(-8, 0, 0))
    m.box('Tank', x, d / 2 - .11, .34, bw * 1.1, .20, h * .42, 'white')
    m.box('TankLid', x, d / 2 - .11, .34 + h * .42, bw * 1.18, .22, .05, 'cream')
    m.post('Flush', x, d / 2 - .11, .39 + h * .42, .035, .025, 'gold')
    if o.bars:
        for sx in (-1, 1):
            m.box('GrabBar', sx * .42, -.02, .72, .05, d * .8, .05, 'blue')
            m.box('GrabPost', sx * .42, d * .36, 0, .05, .05, .74, 'steel')
            m.box('GrabPostFront', sx * .42, -d * .36, 0, .05, .05, .74, 'steel')


def _shower_head(m, x, y, z, h):
    m.box('Riser', x, y, z + h * .35, .035, .035, h * .56, 'gold')
    m.box('HeadArm', x, y - .10, z + h * .90, .035, .24, .035, 'gold')
    m.box('RainHead', x, y - .20, z + h * .87, .20, .20, .035, 'gold')
    m.post('Valve', x, y - .035, z + h * .44, .05, .05, 'gold', axis='y')


def shower(m, w, d, h, o):
    depth = max(d, .12)
    if o.curtain:
        m.box('Rod', 0, 0, h - .06, w, .04, .04, 'gold')
        n = 9
        for i, x in enumerate(rows(n, w * .96)):
            m.box('CurtainFold', x, (.012 if i % 2 else -.012), .08, w * .96 / n, .03, h - .16, ('white', 'mint')[i % 2])
            m.post('Ring', x, 0, h - .09, .03, .03, 'gold', axis='x')
        return
    if d > .5:
        m.box('Tray', 0, 0, 0, w, d, .10, 'white')
        m.box('TrayInset', 0, 0, .09, w * .82, d * .82, .02, 'sky')
        m.box('BackWall', 0, d / 2 - .03, .10, w, .06, h - .10, 'mint')
        m.box('SideWall', w / 2 - .03, 0, .10, .06, d - .1, h - .10, 'mint')
        for z in (.45, .9, 1.35):
            m.box('TileLine', 0, d / 2 - .064, z, w * .94, .012, .03, 'white', soft=0)
        m.box('GlassFront', 0, -d / 2 + .03, .10, w - .08, .03, h - .22, 'glass')
        m.box('GlassSide', -w / 2 + .03, 0, .10, .03, d - .08, h - .22, 'glass')
        for x, y in ((-w / 2 + .03, -d / 2 + .03), (w / 2 - .03, -d / 2 + .03)):
            m.box('CornerPost', x, y, .10, .06, .06, h - .12, 'gold')
        m.box('TopRail', 0, -d / 2 + .03, h - .10, w, .06, .06, 'gold')
        m.box('DoorPull', w * .22, -d / 2 - .01, h * .42, .035, .05, .32, 'gold')
        _shower_head(m, 0, d / 2 - .09, 0, h)
        return
    m.box('Kerb', 0, 0, 0, w, depth, .07, 'white')
    for i, x in enumerate(rows(2, w * .96)):
        m.box(f'GlassPanel_{i}', x, 0, .07, w * .48 - .02, .03, h - .13, 'glass')
    for sx in (-1, 0, 1):
        m.box('Post', sx * (w / 2 - .025), 0, .05, .05, .06, h - .05, 'gold')
    m.box('TopRail', 0, 0, h - .06, w, .06, .06, 'gold')
    m.box('DoorPull', .09, -.05, h * .42, .035, .05, .30, 'gold')
    m.box('FrostBand', 0, -.01, h * .50, w * .9, .035, .10, 'white')


def shower_part(m, w, d, h, o):
    if o.kind == 'tray':
        m.box('Pedestal', 0, 0, 0, w, d, h * .10, 'white')
        m.box('Inset', 0, 0, h * .09, w * .84, d * .84, h * .03, 'sky')
        m.post('Drain', 0, 0, h * .12, .05, .015, 'steel')
        m.box('Wall', 0, d / 2 - .03, h * .10, w, .06, h * .90, 'mint')
        _shower_head(m, 0, d / 2 - .08, h * .05, h * .94)
    elif o.kind == 'head':
        m.box('WallPanel', 0, d / 2 - .03, 0, w * .7, .06, h, 'mint')
        _shower_head(m, 0, d / 2 - .08, 0, h)
        for i in range(5):
            m.box('WaterStream', (i - 2) * .04, d / 2 - .28, h * .35, .014, .014, h * .5, 'sky', soft=0)
    elif o.kind == 'seat':
        m.legs(w, d, h * .5, .06, 'steel')
        m.box('Seat', 0, 0, h * .48, w, d, .08, 'white')
        m.box('Backrest', 0, d / 2 - .04, h * .62, w, .06, h * .38, 'blue')
        for sx in (-1, 1):
            m.box('ArmRest', sx * (w / 2 - .03), 0, h * .70, .05, d * .9, .05, 'blue')
    else:  # grab bars
        m.box('WallPanel', 0, d / 2 - .03, 0, w, .06, h, 'white')
        m.box('BarLevel', 0, d / 2 - .14, h * .45, w * .84, .05, .05, 'blue')
        m.box('BarUpright', -w * .36, d / 2 - .14, h * .45, .05, .05, h * .45, 'blue')
        for x, z in ((-.36, .45), (.36, .45), (-.36, .86)):
            m.box('BarMount', x * w, d / 2 - .09, h * z, .08, .10, .07, 'steel')


def bathtub(m, w, d, h, o):
    rim = min(h, .58)
    m.legs(w * .86, d * .86, .10, .10, 'gold', 'TubFoot')
    m.box('TubBody', 0, 0, .08, w * .94, d * .90, rim - .13, o.c or 'teal', top=1.04)
    m.box('TubRim', 0, 0, rim - .07, w, d, .07, 'white')
    m.box('Water', 0, 0, rim - .015, w * .86, d * .72, .03, 'water')
    for x, y, r in ((-.5, .05, .10), (-.36, -.10, .08), (-.55, -.08, .07), (-.28, .10, .065)):
        m.blob('Bubble', x * w * .7, y, rim + .03, r, r, r * .7, 'white')
    m.box('TapPost', w * .40, d * .25, rim, .05, .05, h - rim, 'gold')
    m.box('TapSpout', w * .33, d * .25, h - .05, .18, .05, .05, 'gold')


def towels(m, w, d, h, o):
    """Towel rails, shelves, warmers and hanging robes on a frame."""
    if o.shelf:
        for z in ((h * .30, h * .72) if h > .5 else (h * .3,)):
            m.box('Shelf', 0, 0, z, w, d, .05, 'oak')
            for i, x in enumerate(rows(3, w * .9)):
                for k in range(2):
                    m.box('Towel', x, 0, z + .05 + k * .085, w * .26, d * .8, .08, ('white', 'mint', 'coral')[(i + k) % 3])
        for sx in (-1, 1):
            m.box('Bracket', sx * w * .42, d * .3, 0, .05, d * .4, h * .92, 'walnut')
        return
    for sx in (-1, 1):
        m.box('Post', sx * (w / 2 - .03), 0, 0 if o.stand else h * .1, .05, .05, h * (1 if o.stand else .9), 'gold')
        if o.stand:
            m.box('Foot', sx * (w / 2 - .03), 0, 0, .07, d, .06, 'gold')
    for i, z in enumerate((.92, .55) if h > .5 else (.9,)):
        m.box('Rail', 0, 0, h * z, w, .04, .04, 'gold')
        for k, x in enumerate(rows(2, w * .84)):
            tall = h * .30
            m.box('Towel', x, 0, h * z - tall + .02, w * .36, max(.07, d * .35), tall + .04, ('white', 'mint', 'coral')[(i + k) % 3])


def mirror(m, w, d, h, o):
    f = o.c or 'gold'
    z = 0
    if o.stand:
        for sx in (-1, 1):
            m.box('Foot', sx * w * .38, 0, 0, .08, max(d, .34), .06, f)
        z = .05
    m.box('Frame', 0, 0, z, w, min(d, .08), h - z, f)
    m.box('MirrorGlass', 0, -min(d, .08) / 2 - .002, z + .06, w - .12, .02, h - z - .12, 'mirror')
    for x, k in ((-.20, .42), (-.08, .30)):
        m.box('Shine', x * w, -min(d, .08) / 2 - .014, h * .42, w * .05, .01, h * k, 'white', rot=(0, 25, 0), soft=0)
    if o.lit:
        for sx in (-1, 1):
            m.box('LightBar', sx * (w / 2 - .035), -min(d, .08) / 2 - .01, z + h * .1, .045, .035, h * .8, 'glow')
    if o.crest:
        m.box('Crest', 0, -.02, h - .06, w * .34, min(d, .08) * 1.05, .06, 'coral')


def hairdryer(m, w, d, h, o):
    m.box('WallPlate', 0, d / 2 - .03, h * .25, w * .62, .05, h * .7, 'white')
    m.box('Holder', 0, 0, h * .52, w * .40, d * .7, h * .12, 'steel')
    m.box('DryerGrip', -w * .05, -d * .06, h * .12, w * .18, .07, h * .46, o.c or 'coral', rot=(0, 10, 0))
    m.post('DryerBody', 0, -d * .06, h * .72, h * .13, w * .74, o.c or 'coral', axis='x')
    m.post('Nozzle', -w * .42, -d * .06, h * .72, h * .10, w * .14, 'charcoal', axis='x')
    m.box('Cord', w * .20, -.01, 0, .03, .03, h * .45, 'charcoal')


# --- housekeeping, carts and engineering ---------------------------------------------

def cart(m, w, d, h, o):
    """Everything on wheels. kind picks the load."""
    c, a, kind = o.c or 'teal', o.a or 'mint', o.kind or 'house'
    m.wheels(w * .74, d * .78, .075)
    m.box('Deck', 0, 0, .13, w * .94, d * .94, .07, c)
    z = .20
    flat = kind in ('flat', 'mattress', 'chairs', 'platform')
    if not o.nohandle:
        for sx in (-1, 1):
            m.box('HandlePost', sx * w * .40, d * .46, z - .02, .05, .05, max(h - z - .04, .05), 'gold' if o.gold else 'charcoal')
        m.box('HandleBar', 0, d * .46, h - .07, w * .84, .06, .06, 'gold' if o.gold else 'charcoal')
    if kind == 'house':
        for sx in (-1, 1):
            m.box('SidePanel', sx * w * .44, 0, z, .05, d * .84, h * .66, c)
        for k, sz in enumerate((.42, .64)):
            m.box('Shelf', 0, 0, h * sz, w * .86, d * .82, .04, a)
        for zz, name in ((z, 'linen'), (h * .42 + .04, 'linen'), (h * .64 + .04, 'bottle' if not o.lux else 'gift')):
            for i, y in enumerate(rows(2, d * .72)):
                _goods(m, name, 0, y, zz, w * .72, d * .32, h * .22, i)
        m.box('LaundryBag', 0, -d * .42, z + .02, w * .62, d * .16, h * .60, 'cream' if not o.lux else 'burgundy', top=1.1)
        m.box('BagRim', 0, -d * .42, z + h * .60, w * .72, d * .18, .05, 'gold')
    elif kind == 'bin':
        m.box('Bin', 0, -.02, z, w * .86, d * .82, h * .62, c, top=1.10)
        m.box('BinRim', 0, -.02, z + h * .60, w * .97, d * .92, .06, a)
        if o.load == 'linen':
            for i, (x, y) in enumerate(((-.2, -.2), (.2, -.1), (-.1, .2), (.2, .25))):
                m.box('Laundry', x * w, y * d, z + h * .60, w * .36, d * .30, .16, ('white', 'mint', 'cream', 'coral')[i], rot=(8, 6 * (-1) ** i, 15 * i))
        elif o.load == 'waste':
            for i, (x, y) in enumerate(((-.2, -.2), (.2, .05), (-.1, .25))):
                m.blob('Bag', x * w, y * d, z + h * .66, w * .24, w * .24, h * .15, 'charcoal' if i % 2 else 'slate')
        m.box('Badge', 0, -d * .455, z + h * .28, w * .3, .03, w * .3, 'white')
        m.box('BadgeMark', 0, -d * .475, z + h * .28 + w * .07, w * .16, .03, w * .16, o.mark or 'coral', rot=(0, 45, 0))
    elif kind == 'luggage':
        for sy in (-1, 1):
            for sx in (-1, 1):
                m.box('Upright', sx * w * .42, sy * d * .42, z, .05, .05, h - z - .10, 'gold' if o.gold else 'charcoal')
            m.box('TopArch', 0, sy * d * .42, h - .13, w * .84, .06, .06, 'gold' if o.gold else 'charcoal')
        m.box('HangRail', 0, 0, h - .13, .05, d * .84, .05, 'gold' if o.gold else 'charcoal')
        m.box('Carpet', 0, 0, z, w * .82, d * .82, .03, 'burgundy' if o.gold else 'charcoal')
        for x, y, cw, cd, ch, cc in ((-.16, .1, .26, .42, .50, 'coral'), (.18, .16, .24, .36, .36, 'mustard'), (.14, -.22, .30, .22, .30, 'navy')):
            m.box('Suitcase', x * w, y * d, z + .03, cw * w * 1.1, cd * d, ch * h * .62, cc)
            m.box('SuitcaseHandle', x * w, y * d, z + .03 + ch * h * .62, .10, .04, .04, 'dark')
        if o.cover:
            m.box('Cover', 0, 0, h * .55, w * .90, d * .92, h * .36, o.cover, top=.94)
    elif kind == 'meal':
        m.box('Cloth', 0, 0, z, w * .90, d * .90, h * .52, 'white')
        m.box('ClothTrim', 0, 0, z + .02, w * .92, d * .92, .06, 'coral')
        t = z + h * .52
        m.box('TableTop', 0, 0, t, w * .98, d * .96, .05, 'white')
        for i, y in enumerate((-.22, .22)):
            m.post('Plate', 0, y * d, t + .05, w * .22, .02, 'steel')
            m.post('Cloche', 0, y * d, t + .07, w * .19, .13, 'steel', top=.45)
            m.blob('ClocheKnob', 0, y * d, t + .215, .02, .02, .02, 'gold', 0)
        m.post('Vase', w * .32, 0, t + .05, .03, .10, 'sky')
        m.blob('Flower', w * .32, 0, t + .19, .045, .045, .045, 'coral', 0)
    elif kind == 'tools':
        m.box('Chest', 0, -.02, z, w * .86, d * .80, h * .58, c)
        for k in range(3):
            m.box('Drawer', 0, -d * .43, z + .03 + k * h * .185, w * .78, .04, h * .165, a)
            m.box('DrawerPull', 0, -d * .46, z + .03 + k * h * .185 + h * .08, w * .34, .03, .03, 'gold')
        for i, x in enumerate(rows(3, w * .7)):
            m.box('Tool', x, 0, z + h * .58, .05, d * .4, .05, ('coral', 'mustard', 'steel')[i])
        m.box('Toolbox', 0, d * .2, z + h * .58, w * .5, d * .26, .14, 'red')
    elif kind == 'shelves':
        for k in range(2):
            zz = z + (h * .36) * k
            m.box('Tier', 0, 0, zz, w * .94, d * .9, .05, a)
            for i, y in enumerate(rows(2, d * .8)):
                _goods(m, o.load or 'crate', 0, y, zz + .05, w * .8, d * .36, h * .30, i + k)
        for sx in (-1, 1):
            for sy in (-1, 1):
                m.box('Post', sx * w * .43, sy * d * .41, z, .05, .05, h * .44, 'charcoal')
    elif kind == 'mattress':
        for i, y in enumerate((-.14, .10)):
            m.box('Mattress', 0, 0, z + .02 + i * .20, w * .92, d * .92, .18, ('white', 'sky')[i])
            m.box('MattressBand', 0, 0, z + .07 + i * .20, w * .93, d * .93, .05, 'teal')
    elif kind == 'chairs':
        for k in range(5):
            m.box('SeatStack', 0, -.05, z + .08 + k * .10, w * .62, d * .50, .07, 'coral' if k % 2 else 'mustard')
        for sx in (-1, 1):
            m.box('StackLeg', sx * w * .30, -.05, z, .05, d * .46, .62, 'gold')
        m.box('ChairBack', 0, d * .20, z + .50, w * .62, .08, .36, 'coral')
    elif o.load == 'crate':
        for i, (x, y, s) in enumerate(((-.18, .12, .42), (.2, .18, .36), (.0, -.24, .40))):
            m.box('Crate', x * w, y * d, z, s * w, s * w, s * w * .8, ('oak', 'sand', 'oak')[i])
            m.box('CrateTape', x * w, y * d, z + .005, .06, s * w * 1.02, s * w * .81, 'cream')


def handtruck(m, w, d, h, o):
    for sx in (-1, 1):
        m.box('Upright', sx * w * .28, d * .1, .06, .055, .055, h - .10, 'coral')
        at = (sx * w * .40, d * .22, .12)
        m.post(f'MOV_Wheel_{"R" if sx < 0 else "L"}', *at, .12, .07, 'charcoal', axis='x', pivot=at)
        m.post('Hub', *at, .045, .09, 'gold', axis='x')
        m.box('Grip', sx * w * .28, d * .22, h - .09, .06, d * .4, .06, 'charcoal')
    for z in (.32, .62, .90):
        m.box('CrossBar', 0, d * .1, h * z * .9, w * .56, .045, .055, 'coral')
    m.box('ToePlate', 0, -d * .22, .02, w * .74, d * .52, .035, 'steel')


def bin_(m, w, d, h, o):
    c, a = o.c or 'slate', o.a or 'coral'
    if o.round:
        m.post('Body', 0, 0, 0, w * .42, h * .80, c, top=1.12)
        m.post('Rim', 0, 0, h * .78, w * .49, h * .08, a)
        if o.load:
            for x, y in ((-.14, 0), (.12, .1), (.04, -.14)):
                m.blob('Laundry', x * w, y * w, h * .88, w * .19, w * .19, h * .11, ('white', 'mint', 'cream')[int(abs(x) * 20) % 3])
        elif h > .4:
            m.post('Lid', 0, 0, h * .86, w * .44, h * .14, c, top=.7)
        else:
            m.box('Paper', .02, 0, h * .78, w * .3, w * .3, h * .16, 'white', rot=(20, 10, 30))
        return
    m.box('Body', 0, .01, .03, w * .90, d * .88, h * .74, c, top=1.05)
    m.box('Feet', 0, 0, 0, w * .8, d * .8, .04, 'charcoal')
    m.box('Lid', 0, 0, h * .77, w, d, h * .10, a)
    m.box('LidTop', 0, 0, h * .87, w * .80, d * .80, h * .13, a, top=.8)
    m.box('Slot', 0, -d * .455, h * .62, w * .5, .04, h * .10, 'black')
    m.box('Mark', 0, -d * .455, h * .28, min(w, h) * .34, .03, min(w, h) * .34, 'white', rot=(0, 45 if o.mark != 'square' else 0, 0))
    if o.load:
        m.box('Laundry', 0, 0, h * .9, w * .7, d * .7, h * .1, 'white')


def cleaner(m, w, d, h, o):
    c = o.c or 'coral'
    if o.kind == 'upright':
        m.box('FloorHead', 0, -d * .28, .02, w, d * .44, .13, 'charcoal')
        m.box('HeadTrim', 0, -d * .48, .05, w * .9, .04, .05, c)
        m.box('Motor', 0, -d * .02, .13, w * .56, d * .40, h * .26, c)
        m.box('DustBag', 0, .02, .13 + h * .24, w * .46, d * .32, h * .36, 'mustard', top=.7)
        m.box('Pole', 0, d * .10, h * .30, .05, .05, h * .62, 'steel')
        m.box('Grip', 0, d * .02, h * .92, .07, .22, .08, 'charcoal')
        for sx in (-1, 1):
            m.post('Wheel', sx * w * .30, d * .22, .07, .07, .05, 'black', axis='x')
    elif o.kind == 'canister':
        m.wheels(w * .5, d * .6, .06, x=-w * .12)
        m.post('Drum', -w * .12, 0, .08, min(w, d) * .42, h * .32, c)
        m.post('DrumLid', -w * .12, 0, .08 + h * .32, min(w, d) * .44, .07, 'charcoal')
        m.blob('Face', -w * .12, 0, .16 + h * .34, min(w, d) * .30, min(w, d) * .30, .08, 'charcoal')
        for sx in (-1, 1):
            m.blob('Eye', -w * .12 + sx * .05, -min(w, d) * .41, .08 + h * .22, .03, .02, .035, 'white', 0)
        m.box('Hose', w * .18, 0, h * .32, w * .40, .06, .06, 'black', rot=(0, -28, 0))
        m.box('Wand', w * .36, 0, .08, .05, .05, h * .90, 'steel', rot=(0, 6, 0))
        m.box('Nozzle', w * .42, -.02, 0, .12, d * .7, .07, 'charcoal')
    elif o.kind == 'mop':
        m.wheels(w * .7, d * .7, .05)
        m.box('Bucket', 0, 0, .08, w * .84, d * .84, h * .42, 'mustard', top=1.15)
        m.box('Water', 0, 0, .08 + h * .42, w * .78, d * .78, .02, 'water')
        m.box('Wringer', w * .22, 0, h * .50, w * .38, d * .74, h * .22, 'blue')
        m.box('MopPole', -w * .20, 0, h * .30, .04, .04, h * .70, 'oak', rot=(0, -6, 0))
        m.blob('MopHead', -w * .18, 0, h * .60, w * .16, d * .22, h * .10, 'white')
    elif o.kind == 'buffer':
        r = min(w, d) * .5
        m.post('Pad', 0, 0, 0, r, .05, 'white', sides=10)
        m.post('Skirt', 0, 0, .04, r * .96, .10, c, sides=10)
        m.box('Motor', 0, 0, .13, r * .9, r * .9, h * .22, 'charcoal')
        m.box('MotorCap', 0, 0, .13 + h * .22, r * .8, r * .8, .07, c)
        m.box('Pole', 0, d * .20, h * .22, .055, .055, h * .72, 'steel', rot=(-12, 0, 0))
        m.box('Grip', 0, d * .32, h - .08, w * .84, .06, .07, 'charcoal')


def ladder(m, w, d, h, o):
    dd = max(d, .3)
    n = 3 if h < 1.4 else 6
    if o.lean:
        dd = d
        for sx in (-1, 1):
            m.box('Rail', sx * (w / 2 - .04), -.02, 0, .06, .05, h, 'mustard')
            m.box('InnerRail', sx * (w / 2 - .10), .035, h * .05, .05, .04, h * .92, 'orange')
        for i in range(n + 1):
            m.box('Rung', 0, 0, h * (.10 + .8 * i / n), w * .8, .05, .045, 'steel')
        return
    pitch = math.degrees(math.atan2(dd * .42, h))
    for sx in (-1, 1):
        m.box('FrontRail', sx * (w / 2 - .04), -dd * .24, 0, .06, .05, h * .97, 'mustard', rot=(-pitch, 0, 0))
        m.box('BackRail', sx * (w / 2 - .06), dd * .24, 0, .05, .045, h * .97, 'charcoal', rot=(pitch, 0, 0))
        m.box('Foot', sx * (w / 2 - .04), -dd * .46, 0, .08, .08, .05, 'black')
    for i in range(n):
        t = (i + 1) / (n + 1)
        m.box('Step', 0, -dd * (.46 - .42 * t), h * t, w * .82, .14, .05, 'steel')
    m.box('TopStep', 0, 0, h - .06, w, .18, .06, 'mustard')


def wet_sign(m, w, d, h, o):
    for sy in (-1, 1):
        m.box('Board', 0, sy * .13, 0, w * .92, .03, h * .98, 'mustard', top=(.55, 1), rot=(-sy * 11, 0, 0))
    m.box('Hinge', 0, 0, h - .05, w * .4, .07, .05, 'orange')
    m.box('WarningPlate', 0, -.155, h * .40, w * .34, .02, h * .28, 'black', rot=(11, 0, 0), top=(.15, 1))
    m.box('WarningMark', 0, -.178, h * .44, .035, .02, h * .13, 'mustard', rot=(11, 0, 0))


def pallet(m, w, d, h, o):
    for x in (-1, 0, 1):
        m.box('Runner', x * (w / 2 - .06), 0, 0, .10, d, h * .55, 'wood')
    for i, y in enumerate(rows(5, d)):
        m.box('Board', 0, y, h * .55, w, d / 5 - .04, h * .28, ('oak', 'sand')[i % 2])
    if h > .3 or o.load:
        m.box('Crate', 0, 0, h * .83, w * .7, d * .7, h * .17, 'sand')


def workbench(m, w, d, h, o):
    top = h * .52
    m.legs(w, d, top - .08, .10, 'wood')
    m.box('Worktop', 0, 0, top - .09, w, d, .09, 'oak')
    m.box('LowerShelf', 0, 0, .18, w * .86, d * .8, .05, 'wood')
    m.box('Toolbox', -w * .24, 0, .23, .42, .28, .22, 'red')
    m.box('Crate', w * .22, 0, .23, .36, .36, .26, 'sand')
    m.box('Pegboard', 0, d / 2 - .03, top, w * .96, .05, h - top, 'mint')
    _pegs(m, w * .9, d / 2 - .075, top + .08, h - top - .12)
    m.box('Vice', w * .36, -d * .28, top, .16, .20, .13, 'blue')
    m.box('ViceBar', w * .36, -d * .42, top + .05, .20, .03, .03, 'steel')
    m.box('Plank', -w * .10, -.08, top, .55, .14, .04, 'sand', rot=(0, 0, 10))


def _pegs(m, w, y, z, h):
    x = rows(5, w)
    m.box('HammerShaft', x[0], y, z, .04, .03, h * .8, 'oak')
    m.box('HammerHead', x[0], y, z + h * .68, .17, .05, h * .15, 'slate')
    m.box('SawBlade', x[1], y, z + h * .12, .12, .02, h * .62, 'steel', top=(.5, 1))
    m.box('SawGrip', x[1], y, z + h * .74, .13, .04, h * .16, 'coral')
    m.box('Spanner', x[2], y, z + h * .1, .045, .025, h * .7, 'steel')
    m.box('SpannerHead', x[2], y, z + h * .74, .12, .03, h * .14, 'steel')
    m.box('DriverGrip', x[3], y, z + h * .5, .055, .045, h * .36, 'mustard')
    m.box('DriverShaft', x[3], y, z + h * .1, .022, .022, h * .42, 'steel', soft=0)
    m.post('Tape', x[4], y, z + h * .5, min(.10, h * .24), .05, 'mustard', axis='y')


def pegboard(m, w, d, h, o):
    m.box('Frame', 0, d / 2 - .04, h * .28, w, .07, h * .72, 'wood')
    m.box('Board', 0, d / 2 - .085, h * .31, w * .94, .03, h * .66, 'mint')
    _pegs(m, w * .9, d / 2 - .12, h * .52, h * .34)
    for sx in (-1, 1):
        m.box('Leg', sx * (w / 2 - .06), d / 2 - .06, 0, .08, .08, h * .30, 'wood')
    m.box('Tray', 0, -.02, h * .30, w * .9, d * .7, .06, 'wood')
    for i, x in enumerate(rows(4, w * .8)):
        m.box('PartsTub', x, -.02, h * .33, w * .17, d * .55, .10, ('coral', 'blue', 'mustard', 'green')[i], top=1.1)


def toolbox(m, w, d, h, o):
    c = o.c or 'red'
    m.box('Box', 0, 0, 0, w, d, h * .52, c)
    m.box('Lid', 0, 0, h * .52, w * 1.0, d * 1.0, h * .22, o.a or 'coral', top=(.94, .7))
    for sx in (-1, 1):
        m.box('Latch', sx * w * .28, -d / 2 - .005, h * .42, .06, .03, h * .18, 'gold')
        m.box('GripPost', sx * w * .22, 0, h * .72, .04, .04, h * .22, 'charcoal')
    m.box('Grip', 0, 0, h * .90, w * .52, .06, h * .10, 'charcoal')


def camera(m, w, d, h, o):
    if o.dome:
        m.post('Mount', 0, 0, h * .62, w * .5, h * .38, 'white')
        m.blob('Dome', 0, 0, h * .56, w * .38, w * .38, h * .56, 'black')
        m.blob('Light', w * .2, -w * .30, h * .56, .012, .012, .012, 'red', 0)
        return
    m.box('WallPlate', 0, d / 2 - .02, h * .25, w * .8, .04, h * .7, 'white')
    m.box('Arm', 0, d * .20, h * .52, .04, d * .5, .04, 'steel')
    m.box('CameraBody', 0, -d * .15, h * .42, w * .62, d * .62, h * .40, 'white', rot=(8, 0, 0))
    m.box('Hood', 0, -d * .18, h * .80, w * .74, d * .64, h * .07, 'teal', rot=(8, 0, 0))
    m.post('Lens', 0, -d * .46, h * .55, w * .20, .05, 'black', axis='y')
    m.box('CableBox', 0, d * .3, 0, w * .4, .06, h * .28, 'steel')


def extinguisher(m, w, d, h, o):
    m.box('Bracket', 0, d / 2 - .02, h * .15, w * .8, .035, h * .7, 'white')
    m.post('Cylinder', 0, -.01, 0, w * .33, h * .72, 'red')
    m.post('Shoulder', 0, -.01, h * .72, w * .33, h * .10, 'red', top=.45)
    m.box('Valve', 0, -.01, h * .82, w * .22, .05, h * .08, 'charcoal')
    m.box('Lever', 0, -.05, h * .91, w * .5, .05, h * .07, 'charcoal', rot=(0, -10, 0))
    m.box('Hose', w * .36, -.01, h * .36, .035, .035, h * .48, 'black')
    m.box('Label', 0, -w * .33, h * .30, w * .36, .02, h * .24, 'white')


def tank(m, w, d, h, o):
    c = o.c or 'coral'
    if o.box:
        m.box('Feet', 0, 0, 0, w * .92, d * .84, .08, 'charcoal')
        m.box('Shell', 0, 0, .07, w, d * .94, h - .12, c)
        m.box('ShellTop', 0, 0, h - .07, w * .96, d * .9, .07, 'slate')
        for i, x in enumerate(rows(2, w * .9)) if o.fans else ():
            m.post('FanRing', x, -d * .47, h * .48, min(w * .20, h * .32), .05, 'charcoal', axis='y')
            for a in (0, 60, 120):
                m.box('FanBlade', x, -d * .505, h * .48 - min(w * .16, h * .26), .06, .025, min(w * .32, h * .52), 'steel', rot=(0, a, 0))
        if not o.fans:
            for k in range(5):
                m.box('Vent', -w * .22, -d * .48, h * (.25 + .1 * k), w * .36, .03, .035, 'black')
            m.box('Panel', w * .24, -d * .48, h * .30, w * .32, .04, h * .42, 'cream')
            for k, cc in enumerate(('green', 'red', 'mustard')):
                m.post('Button', w * (.16 + .08 * k), -d * .51, h * .60, .022, .03, cc, axis='y')
            m.box('Exhaust', w * .36, d * .2, h - .03, .09, .09, .03, 'black')
        return
    r = min(w, d) * .46
    m.legs(w * .8, d * .8, h * .12, .07, 'charcoal')
    m.post('Drum', 0, 0, h * .10, r, h * .68, c)
    m.post('Dome', 0, 0, h * .78, r, h * .10, c, top=.5)
    for z in (.22, .62):
        m.post('Hoop', 0, 0, h * z, r * 1.04, h * .04, 'gold')
    m.box('Pipe', 0, 0, h * .86, .08, .08, h * .14, 'steel')
    m.box('PipeOut', w * .22, 0, h * .92, w * .48, .07, .07, 'steel')
    m.post('Gauge', 0, -r * .98, h * .52, r * .26, .06, 'white', axis='y')
    m.box('Needle', .01, -r * .98 - .035, h * .52, .015, .015, r * .2, 'red', rot=(0, 30, 0), soft=0)
    m.box('Hatch', 0, -r * .95, h * .20, r * .7, .06, h * .16, 'charcoal')


def hose(m, w, d, h, o):
    m.box('Stand', 0, d / 2 - .04, 0, w * .7, .07, h, 'slate')
    r = min(w, h) * .42
    m.post('HoseCoil', 0, -.02, h * .55, r, d * .5, 'green', axis='y')
    m.post('CoilInner', 0, -.04, h * .55, r * .62, d * .54, 'leaf', axis='y')
    m.post('Hub', 0, -.06, h * .55, r * .28, d * .58, 'gold', axis='y')
    m.box('HoseEnd', r * .86, -.02, h * .10, .06, .06, h * .42, 'green')
    m.box('Nozzle', r * .86, -.02, 0, .08, .08, h * .12, 'gold')


def bumper(m, w, d, h, o):
    m.box('Plate', 0, d / 2 - .03, 0, w, .06, h, 'slate')
    for x in rows(3, w * .9):
        m.box('RubberBlock', x, -.02, .03, w * .26, d * .78, h - .06, 'black')
    m.box('HazardBand', 0, -.03, h * .42, w * .92, d * .82, h * .16, 'mustard')


def press(m, w, d, h, o):
    m.box('Stand', 0, .05, 0, w * .5, d * .6, h * .48, 'slate')
    m.box('Bed', 0, 0, h * .48, w, d * .72, .10, 'steel')
    m.box('Pad', 0, 0, h * .48 + .10, w * .94, d * .66, .05, 'mint')
    m.box('Shirt', 0, -.02, h * .48 + .15, w * .44, d * .44, .02, 'white')
    m.box('ArmPost', 0, d * .40, h * .48, .10, .10, h * .42, 'slate')
    m.box('PressPlate', 0, .02, h * .84, w * .94, d * .66, .12, 'coral', rot=(-14, 0, 0))
    m.box('PressGrip', 0, -d * .38, h * .80, w * .5, .05, .05, 'charcoal')


# --- gym and spa -----------------------------------------------------------------------

def gym(m, w, d, h, o):
    GYM[o.kind](m, w, d, h, o)


def _console(m, x, y, z, w=.34):
    m.box('Console', x, y, z, w, .10, .26, 'charcoal', rot=(-18, 0, 0))
    m.box('Display', x, y - .06, z + .06, w * .76, .03, .15, 'sky', rot=(-18, 0, 0))


def _treadmill(m, w, d, h, o):
    dy = d
    m.box('Deck', 0, 0, .04, w, dy, .16, 'charcoal')
    m.box('Belt', 0, 0, .19, w * .92, dy * .74, .025, 'slate')
    for sy in (-1, 1):
        m.box('SideRail', 0, sy * dy * .42, .19, w * .94, dy * .10, .05, o.c or 'coral')
        m.box('Upright', w * .38, sy * dy * .42, .2, .08, .07, h - .30, 'steel')
        m.box('HandRail', w * .24, sy * dy * .42, h * .68, w * .30, .05, .06, 'charcoal')
    m.box('MotorHood', w * .42, 0, .18, w * .16, dy * .8, .14, o.c or 'coral')
    m.box('ConsoleBar', w * .38, 0, h - .28, .12, dy * .92, .22, 'charcoal')
    m.box('Display', w * .33, 0, h - .22, .06, dy * .62, .20, 'sky', rot=(0, 15, 0))


def _elliptical(m, w, d, h, o):
    m.box('BaseBeam', 0, 0, .0, w, .12, .10, 'charcoal')
    for x in (-w * .46, w * .46):
        m.box('Foot', x, 0, 0, .08, d, .07, 'charcoal')
    m.post('Flywheel', w * .24, 0, .36, .27, .16, o.c or 'teal', axis='y')
    m.post('FlywheelHub', w * .24, 0, .36, .09, .20, 'gold', axis='y')
    m.box('Column', w * .26, 0, .4, .09, .09, h - .62, 'slate')
    for sy in (-1, 1):
        m.box('Pedal', -w * .18, sy * .16, .30 + sy * .07, .36, .13, .05, 'black')
        m.box('PedalArm', .0, sy * .16, .24 + sy * .05, w * .52, .05, .05, 'steel', rot=(0, sy * 6, 0))
        m.box('MovingArm', w * .13, sy * .22, .42, .05, .05, h * .60, 'steel', rot=(0, -sy * 9, 0))
        m.box('Grip', w * .13 - sy * .10, sy * .22, h * .84, .06, .06, .18, o.c or 'teal', rot=(0, -sy * 9, 0))
    m.box('Console', w * .24, 0, h - .26, .10, .32, .26, 'charcoal')
    m.box('Display', w * .18, 0, h - .22, .03, .25, .16, 'sky')


def _bike(m, w, d, h, o):
    for x in (-w * .44, w * .44):
        m.box('Foot', x, 0, 0, .09, d, .07, 'charcoal')
    m.box('BaseBeam', 0, 0, .06, w * .88, .09, .08, 'slate')
    m.post('Flywheel', w * .20, 0, .36, .25, .10, o.c or 'coral', axis='y')
    m.post('Hub', w * .20, 0, .36, .08, .14, 'gold', axis='y')
    m.box('SeatPost', -w * .22, 0, .10, .07, .07, h * .55, 'steel')
    m.box('Saddle', -w * .22, 0, h * .62, .28, .17, .08, 'black', top=.85)
    m.box('FrontPost', w * .32, 0, .10, .07, .07, h * .70, 'slate')
    m.box('HandleBar', w * .26, 0, h * .78, .07, d * .9, .06, 'black')
    m.box('Display', w * .33, 0, h * .84, .05, .24, h * .16, 'sky')
    for sy in (-1, 1):
        m.box('Crank', w * .02, sy * .08, .30, .20, .03, .04, 'steel', rot=(0, sy * 25, 0))
        m.box('Pedal', -w * .06 * sy, sy * d * .4, .24 + sy * .06, .13, .09, .03, 'black')


def _rower(m, w, d, h, o):
    m.box('Rail', -w * .10, 0, .20, w * .78, .10, .08, 'steel')
    for x in (-w * .46, w * .28):
        m.box('Foot', x, 0, 0, .09, d * .8, .07, 'charcoal')
        m.box('FootPost', x, 0, .05, .07, .08, .18, 'charcoal')
    m.box('Seat', -w * .16, 0, .30, .26, .28, .08, 'black')
    m.post('Flywheel', w * .36, 0, h * .52, h * .46, .20, o.c or 'teal', axis='y')
    m.post('FlywheelRing', w * .36, 0, h * .52, h * .28, .24, 'mint', axis='y')
    m.box('Handle', w * .14, 0, .36, .05, d * .7, .05, 'coral')
    m.box('Chain', w * .22, 0, .37, .14, .02, .02, 'steel', soft=0)
    for sy in (-1, 1):
        m.box('FootPad', w * .12, sy * .16, .20, .06, .11, .22, 'charcoal', rot=(0, 20, 0))


def _weights(m, w, d, h, o):
    m.box('BenchPad', -w * .08, 0, h * .30, w * .74, d * .78, .09, o.c or 'coral')
    m.box('BenchFrame', -w * .08, 0, .05, w * .6, .09, .08, 'charcoal')
    for x in (-w * .36, w * .2):
        m.box('Leg', x, 0, 0, .08, d * .9, h * .32, 'charcoal')
    for sy in (-1, 1):
        m.box('Upright', w * .34, sy * d * .40, 0, .07, .06, h * .86, 'steel')
    m.box('Bar', w * .34, 0, h * .82, .04, d * .98 + .1, .04, 'steel')
    for sy in (-1, 1):
        m.post('Plate', w * .34, sy * (d * .5), h * .84, h * .16 + .05, .07, 'teal', axis='y')


def _dumbbells(m, w, d, h, o):
    for sx in (-1, 1):
        m.box('Side', sx * (w / 2 - .04), 0, 0, .07, d, h * .92, 'charcoal')
    for k in range(3):
        z = h * (.12 + .30 * k)
        m.box('Shelf', 0, 0, z, w * .9, d * .8, .05, 'slate', rot=(-6, 0, 0))
        for i, x in enumerate(rows(4, w * .84)):
            c = ('coral', 'mustard', 'teal')[k]
            m.box('DumbbellGrip', x, 0, z + .09, .04, d * .5, .04, 'steel')
            for sy in (-1, 1):
                m.post('DumbbellHead', x, sy * d * .22, z + .11, .06 + .01 * (2 - k), .09, c, axis='y')


def _mats(m, w, d, h, o):
    for sx in (-1, 1):
        m.box('Side', sx * (w / 2 - .03), 0, 0, .06, d, h, 'oak')
    m.box('Base', 0, 0, 0, w * .96, d, .07, 'oak')
    for i in range(5):
        z = .16 + (h - .28) * i / 4.6
        m.post(f'YogaMat_{i}', 0, 0, z, .10, w * .84, ('coral', 'teal', 'mustard', 'lilac', 'mint')[i], axis='x')
        m.post(f'YogaMatStrap_{i}', 0, 0, z, .106, .05, 'white', axis='x')


def _balls(m, w, d, h, o):
    for sx in (-1, 1):
        m.box('Side', sx * (w / 2 - .03), 0, 0, .05, d, h, 'steel')
    for k in range(2):
        z = .08 + h * .48 * k
        m.box('Rail', 0, -d * .3, z, w * .94, .05, .05, 'steel')
        m.box('Rail', 0, d * .3, z, w * .94, .05, .05, 'steel')
        for i, x in enumerate(rows(2, w * .92)):
            m.blob('ExerciseBall', x, 0, z + .22, .21, .21, .20, ('coral', 'teal', 'mustard', 'lilac')[k * 2 + i], 1)


def _cable(m, w, d, h, o):
    m.box('Base', 0, 0, 0, w, d, .07, 'charcoal')
    for sx in (-1, 1):
        m.box('Column', sx * w * .40, d * .1, .06, .12, .14, h - .14, 'slate')
        m.post('Pulley', sx * w * .40, -.02, h * .88, .06, .05, 'gold', axis='x')
        m.box('Cable', sx * w * .40, -.03, h * .46, .015, .015, h * .42, 'black', soft=0)
        m.box('Grip', sx * w * .40, -.03, h * .42, .15, .05, .05, 'coral')
        for k in range(5):
            m.box('WeightPlate', sx * w * .22, d * .1, .10 + k * .07, w * .16, .20, .055, 'black' if k != 4 else 'coral')
    m.box('TopBeam', 0, d * .1, h - .12, w * .94, .14, .12, 'teal')
    m.box('Bench', 0, -d * .2, h * .32, .26, d * .42, .08, 'coral')
    m.box('BenchLeg', 0, -d * .2, .06, .10, d * .3, h * .28, 'charcoal')


def _massage(m, w, d, h, o):
    m.box('Base', 0, 0, .0, w * .7, d * .62, h * .44, 'wood')
    m.box('Shelf', 0, 0, h * .30, w * .72, d * .5, .05, 'oak')
    m.box('TableTop', 0, 0, h * .50, w, d * .92, .08, 'walnut')
    m.box('Pad', 0, 0, h * .50 + .08, w * .96, d * .90, .13, 'white')
    m.box('Blanket', 0, -d * .16, h * .50 + .12, w * .98, d * .46, .11, o.c or 'mint')
    m.box('FaceRest', 0, d * .47, h * .62, w * .44, .16, .12, 'white')
    m.box('TowelRoll', 0, d * .30, h * .50 + .21, w * .56, .14, .10, 'coral')
    if o.lux:
        m.box('GoldTrim', 0, 0, h * .56, w * 1.01, d * .93, .03, 'gold')


def _treatment(m, w, d, h, o):
    m.box('Pedestal', 0, .05, 0, w * .62, d * .34, .26, 'charcoal')
    m.box('SeatPad', 0, -.04, .26, w * .84, d * .42, .16, o.c or 'mint')
    m.box('Backrest', 0, d * .30, .40, w * .84, .16, h * .62, o.c or 'mint', rot=(-24, 0, 0))
    m.box('HeadPad', 0, d * .42, h - .20, w * .5, .14, .17, 'white', rot=(-24, 0, 0))
    m.box('Footrest', 0, -d * .38, .24, w * .74, d * .28, .12, o.c or 'mint', rot=(-8, 0, 0))
    for sx in (-1, 1):
        m.box('Armrest', sx * w * .44, 0, .52, .10, d * .36, .08, 'white')
        m.box('ArmPost', sx * w * .44, .05, .26, .06, .10, .28, 'charcoal')


def _pod(m, w, d, h, o):
    """Curved shells: relaxation and meeting pods."""
    c = o.c or 'teal'
    m.box('PodBase', 0, 0, 0, w, d, .10, 'oak')
    m.box('PodBack', 0, d / 2 - .06, .10, w, .12, h - .20, c)
    for sx in (-1, 1):
        m.box('PodSide', sx * (w / 2 - .05), .02, .10, .10, d - .06, h - .20, c)
        m.box('PodPad', sx * (w / 2 - .11), .02, .30, .03, d * .7, h * .4, o.a or 'mint')
    m.box('PodRoof', 0, 0, h - .12, w, d, .12, c)
    m.box('PodLight', 0, 0, h - .15, w * .5, d * .3, .035, 'glow')
    seats = int(o.n or 1)
    for x in (rows(2, w * .8) if seats > 1 else (0,)):
        m.box('PodSeat', x, .06, .10, w * .8 / (2 if seats > 1 else 1) - .03, d * .55, h * .28, 'cream')
        m.box('PodCushion', x, .20, .10 + h * .28, w * .26, .10, h * .24, 'coral', rot=(-12, 0, 0))
    if seats > 1:
        m.box('PodTable', 0, -.10, h * .44, w * .24, d * .4, .05, 'white')
        m.box('PodTableLeg', 0, -.10, .10, .06, .06, h * .34, 'charcoal')


GYM = {'treadmill': _treadmill, 'elliptical': _elliptical, 'bike': _bike, 'rower': _rower, 'weights': _weights,
       'dumbbells': _dumbbells, 'mats': _mats, 'balls': _balls, 'cable': _cable, 'massage': _massage,
       'treatment': _treatment, 'pod': _pod}


# --- signs, art and screens ----------------------------------------------------------

def _icon(m, kind, x, y, z, s, c):
    """A chunky pictogram s wide, facing -Y, its middle at z."""
    def bar(px, pz, bw, bh, color=c, rot=0):
        m.box('Icon', x + px * s, y, z + pz * s - bh * s / 2, bw * s, .012, bh * s, color, rot=(0, rot, 0), soft=0)

    if kind in ('arrow', 'arrowl'):
        k = 1 if kind == 'arrow' else -1
        bar(-.08 * k, 0, .6, .16)
        bar(.24 * k, .11, .36, .15, rot=45 * k)
        bar(.24 * k, -.11, .36, .15, rot=-45 * k)
    elif kind == 'exit':
        bar(.26, 0, .34, .84, 'white')
        bar(-.22, .24, .16, .16)
        bar(-.20, -.02, .20, .34, rot=14)
        bar(-.30, -.28, .10, .30, rot=24)
        bar(-.10, -.26, .10, .30, rot=-32)
    elif kind == 'no':
        for r, color in ((.46, c), (.32, 'white')):
            m.post('Icon', x, y - (.004 if r < .4 else 0), z, r * s, .012, color, axis='y', soft=0)
        y -= .010
        bar(0, 0, .86, .13, rot=45)
    elif kind == 'person':
        bar(0, .28, .26, .26)
        bar(0, -.16, .46, .50)
    elif kind == 'lotus':
        for px, r in ((-.24, -38), (0, 0), (.24, 38)):
            bar(px, 0, .20, .56, rot=r)
        bar(0, -.30, .6, .12)
    elif kind == 'gym':
        bar(0, 0, .5, .13)
        for sx in (-1, 1):
            bar(sx * .27, 0, .15, .60)
            bar(sx * .42, 0, .11, .38)
    elif kind == 'meeting':
        bar(0, .22, .66, .40)
        bar(0, -.18, .12, .30)
        bar(0, -.36, .5, .12)
    elif kind == 'moon':
        bar(-.06, .05, .52, .52)
        bar(.10, .14, .42, .42, 'navy')
    elif kind == 'broom':
        bar(.08, .16, .10, .60, rot=20)
        bar(-.12, -.28, .42, .26, 'mustard', rot=20)
    elif kind == 'taxi':
        bar(0, -.05, .86, .28)
        bar(0, .18, .48, .24)
        for sx in (-1, 1):
            bar(sx * .26, -.24, .18, .18, 'black')
    elif kind == 'number':
        for px in (-.28, 0, .28):
            bar(px, 0, .16, .56)
    elif kind == 'info':
        bar(0, .32, .20, .18)
        bar(0, -.12, .20, .52)
    elif kind == 'bag':
        bar(0, -.08, .72, .52)
        bar(0, .26, .30, .12)
    elif kind == 'list':
        for k in range(4):
            bar(-.06 if k % 2 else 0, .36 - .23 * k, .62 if k % 2 else .74, .10)
    else:
        raise KeyError(kind)


def sign(m, w, d, h, o):
    c, a = o.c or 'teal', o.a or 'white'
    t = min(max(d, .03), .06)
    icons = [i for i in (o.icon or 'arrow').split('+')]
    z0, zh = 0, h
    if o.stand:
        m.box('Foot', 0, 0, 0, w * .9, max(d, .24), .06, 'charcoal')
        m.box('Pole', 0, .0, .05, .07, .06, h * .62, o.f or 'gold')
        z0, zh = h * (o.at_ or .55), h * (1 - (o.at_ or .55))
    if o.hang:
        z0, zh = 0, h * .56
        m.box('CeilingMount', 0, 0, h - .04, w * .8, max(t, .06), .04, 'charcoal')
        for sx in (-1, 1):
            m.box('Chain', sx * w * .34, 0, zh, .025, .025, h - zh - .02, 'gold')
    if o.bracket:
        m.box('WallPlate', -w / 2 + .04, 0, 0, .08, max(t, .10), h, 'charcoal')
        m.box('BracketArm', 0, 0, h - .09, w * .98, .06, .07, 'charcoal')
        z0, zh = .04, h * .74
        w = w * .82
    m.box('Board', 0, 0, z0, w, t, zh, c)
    if o.frame:
        m.box('BoardRim', 0, .004, z0 - .0, w * 1.0, t * .9, zh, o.frame)
        m.box('BoardPanel', 0, -.006, z0 + zh * .07, w * .92, t, zh * .86, c)
    y = -t / 2 - .010
    n = len(icons)
    size = min(zh * .74, w * .86 / n)
    for i, x in enumerate(rows(n, w * .92)):
        _icon(m, icons[i], x, y, z0 + zh / 2, size, a)


def floor_plaque(m, w, d, h, o):
    m.box('Plaque', 0, 0, 0, w, .035, h, 'charcoal')
    m.box('Face', 0, -.012, h * .05, w * .88, .035, h * .90, 'cream')
    for i, c in enumerate(('teal', 'coral', 'mustard', 'lilac')):
        z = h * (.16 + .18 * i)
        m.box('Row', w * .08, -.03, z, w * .5, .02, h * .07, 'slate', soft=0)
        m.box('RowKey', -w * .30, -.03, z - h * .015, w * .12, .02, h * .10, c, soft=0)


def totem(m, w, d, h, o):
    c = o.c or 'teal'
    m.box('Base', 0, 0, 0, w, d, .10, 'charcoal')
    m.box('Body', 0, 0, .10, w * .86, d * .62, h - .10, c)
    m.box('Header', 0, 0, h - .16, w * .92, d * .72, .16, 'gold')
    if o.screen:
        _screen(m, 'Panel', 0, -d * .32, h * .40, w * .74, h * .46)
        _icon(m, 'info', 0, -d * .32 - .04, h * .66, w * .3, 'white')
        m.box('Shelf', 0, -d * .32, h * .32, w * .7, d * .3, .05, 'cream')
        if o.screen == 'key':
            m.box('CardSlot', w * .16, -d * .33, h * .24, w * .28, .03, .05, 'glow')
        if o.screen == 'charge':
            for i, x in enumerate(rows(3, w * .6)):
                m.box('Phone', x, -d * .32, h * .35, .06, .03, .12, ('coral', 'mustard', 'sky')[i])
        return
    for i, cc in enumerate(('white', 'mustard', 'coral', 'mint')):
        z = h * (.26 + .15 * i)
        m.box('Row', w * .08, -d * .32, z, w * .46, .025, h * .055, 'white', soft=0)
        m.box('RowKey', -w * .28, -d * .32, z - h * .01, w * .13, .025, h * .075, cc, soft=0)


def rack(m, w, d, h, o):
    """Tiered leaflet, magazine and newspaper racks."""
    c = o.c or 'oak'
    m.box('Base', 0, 0, 0, w, d, .08, c)
    m.box('Back', 0, d * .38, .06, w * .94, .06, h - .06, c)
    n, cols = 4 if h > .9 else 2, max(2, round(w / .24))
    for k in range(n):
        z = .12 + (h - .22) * k / n
        y = d * (-.16 + .12 * k)
        m.box('Tier', 0, y, z, w * .92, .10, .05, 'walnut')
        m.box('Lip', 0, y - .06, z, w * .92, .025, .11, 'gold')
        for i, x in enumerate(rows(cols, w * .88)):
            cc = ('coral', 'teal', 'mustard', 'sky', 'lilac')[(i + k * 2) % 5]
            m.box('Leaflet', x, y, z + .05, w * .88 / cols - .03, .04, (h - .22) / n * .78, cc, rot=(-8, 0, 0))
            m.box('LeafletBand', x, y - .025, z + (h - .22) / n * .52, w * .88 / cols - .06, .02, .04, 'white', rot=(-8, 0, 0), soft=0)


def umbrella_stand(m, w, d, h, o):
    r = min(w, d) * .42
    m.post('Pot', 0, 0, 0, r, h * .56, 'teal', top=1.12)
    m.post('PotRim', 0, 0, h * .53, r * 1.18, h * .06, 'gold')
    for i, (x, y) in enumerate(((-.35, .1), (.32, .2), (.02, -.35))):
        c = ('coral', 'mustard', 'navy')[i]
        m.post('Umbrella', x * r, y * r, h * .30, r * .20, h * .44, c, top=.7, rot=(0, x * 14, 0))
        m.box('Handle', x * r * 1.3, y * r, h * .74, .035, .035, h * .22, 'walnut', rot=(0, x * 14, 0))


def coat_rack(m, w, d, h, o):
    if w > .85:
        for sx in (-1, 1):
            m.box('Post', sx * (w / 2 - .04), 0, 0, .06, .06, h, 'gold')
            m.box('Foot', sx * (w / 2 - .04), 0, 0, .08, d, .07, 'gold')
        m.box('Rail', 0, 0, h - .10, w, .05, .05, 'gold')
        m.box('ShelfTop', 0, 0, h - .04, w * .96, d * .6, .04, 'oak')
        xs = rows(5, w * .84)
    else:
        m.post('Post', 0, 0, .04, .04, h - .08, 'walnut')
        m.post('Base', 0, 0, 0, min(w, d) * .42, .06, 'walnut')
        m.blob('Finial', 0, 0, h - .05, .05, .05, .05, 'gold')
        m.box('Pegs', 0, 0, h * .84, w * .7, .05, .05, 'gold')
        xs = (-w * .26, w * .26)
    for i, x in enumerate(xs):
        c = ('coral', 'navy', 'mustard', 'teal', 'burgundy')[i]
        m.box('Coat', x, 0, h * .40, min(.17, w * .32), min(d * .7, .34), h * .46, c, top=.72)
        m.box('Hook', x, 0, h * .85, .03, .03, h * .06, 'steel')


def queue(m, w, d, h, o):
    c, r = o.c or 'burgundy', o.f or 'gold'
    if w < 1.0 and not o.rope:
        m.post('Base', 0, 0, 0, min(w, d) * .5, .06, r)
        m.post('Post', 0, 0, .05, .04, h - .12, r)
        m.blob('Knob', 0, 0, h - .05, .06, .06, .06, r)
        m.box('RopeClip', 0, 0, h * .80, .16, .05, .06, c)
        m.box('RopeEnd', w * .24, 0, h * .66, .08, .06, h * .16, c)
        return
    for sx in (-1, 1):
        x = sx * (w / 2 - d * .5)
        m.post('Base', x, 0, 0, d * .48, .06, r)
        m.post('Post', x, 0, .05, .035, h - .12, r)
        m.blob('Knob', x, 0, h - .05, .055, .055, .055, r)
    span = w - d
    if o.belt:
        m.box('Belt', 0, 0, h * .78, span, .025, .09, c)
        return
    drops = (.10, .20, .235, .20, .10)
    xs = rows(5, span * .98)
    for i, x in enumerate(xs):
        slope = (24, 11, 0, -11, -24)[i]
        m.box('Rope', x, 0, h * (.88 - drops[i]), span / 5 * 1.12, .06, .06, c, rot=(0, slope, 0))


def art(m, w, d, h, o):
    m.box('Frame', 0, 0, 0, w, .05, h, o.f or 'gold')
    m.box('Mount', 0, -.014, h * .07, w * .90, .05, h * .86, 'cream')
    y = -.034

    def shape(name, x, z, sw, sh, c, top=1.0, rot=0):
        m.box(name, x * w, y, z * h, sw * w, .03, sh * h, c, top=(top, 1), rot=(0, rot, 0), soft=0)

    kind = o.kind
    if kind == 'landscape':
        shape('Sky', 0, .14, .78, .72, 'sky')
        y -= .006
        shape('Sun', .22, .56, .13, .18, 'mustard')
        shape('HillBack', -.14, .14, .5, .40, 'mint', .25)
        y -= .006
        shape('HillFront', .16, .14, .46, .28, 'green', .3)
        shape('Field', 0, .14, .78, .12, 'leaf')
    elif kind == 'abstract':
        shape('Ground', 0, .14, .78, .72, 'white')
        y -= .006
        shape('Block', -.18, .30, .34, .44, 'coral', rot=12)
        y -= .006
        shape('Block', .14, .20, .32, .34, 'teal', rot=-16)
        shape('Block', .12, .56, .16, .20, 'mustard', rot=35)
    elif kind == 'building':
        shape('Ground', 0, .14, .78, .72, 'lilac')
        y -= .006
        for i, (x, sh) in enumerate(((-.28, .36), (-.10, .58), (.10, .44), (.28, .54))):
            shape('Tower', x, .14, .16, sh, ('coral', 'cream', 'teal', 'mustard')[i])
        y -= .006
        for x in (-.28, -.10, .10, .28):
            for z in (.22, .34):
                shape('Window', x, z, .06, .06, 'navy')
    elif kind == 'botanical':
        shape('Ground', 0, .14, .78, .72, 'white')
        y -= .006
        shape('Stem', 0, .18, .025, .56, 'forest')
        for i, z in enumerate((.26, .40, .54)):
            shape('Leaf', -.12, z, .24, .10, 'leaf', .3, 28)
            shape('Leaf', .12, z + .05, .24, .10, 'green', .3, -28)
        shape('Bloom', 0, .68, .12, .15, 'coral', rot=45)
    else:
        shape('Ground', 0, .14, .78, .72, 'mustard')
        y -= .006
        for i, x in enumerate((-.26, 0, .26)):
            shape('Pattern', x, .24, .20, .30, ('coral', 'teal', 'burgundy')[i], rot=45)
            shape('Pattern', x, .60, .12, .16, ('teal', 'coral', 'navy')[i], rot=45)


def sculpture(m, w, d, h, o):
    if o.wall:
        m.box('BackPlate', 0, .03, h * .1, w * .8, .05, h * .8, 'walnut')
        for i in range(8):
            a = i * 45
            m.box('Ray', math.sin(math.radians(a)) * w * .28, -.02, h / 2 + math.cos(math.radians(a)) * h * .28 - h * .16, w * .09, .05, h * .32, 'gold', rot=(0, a, 0))
        m.post('Sun', 0, -.05, h / 2, w * .20, .07, 'gold', axis='y')
        return
    base = h * (.55 if o.plinth else .12)
    m.box('Plinth', 0, 0, 0, w * (.9 if o.plinth else .7), d * (.9 if o.plinth else .7), base, o.c or 'cream')
    if o.plinth:
        m.box('PlinthFoot', 0, 0, 0, w, d, .07, 'stone')
        m.box('PlinthTop', 0, 0, base - .05, w, d, .05, 'stone')
    s = h - base
    if o.kind == 'vase':
        m.post('Vase', 0, 0, base, w * .14, s * .3, 'teal', top=1.8)
        m.post('VaseTop', 0, 0, base + s * .3, w * .25, s * .4, 'teal', top=.5)
        m.blob('Bloom', 0, 0, base + s * .82, w * .24, w * .24, s * .18, 'coral')
    elif o.kind == 'loop':
        for a in range(8):
            r = math.radians(a * 45)
            m.box('Loop', math.cos(r) * s * .33, 0, base + s * .50 + math.sin(r) * s * .36 - s * .14, s * .15, w * .2, s * .28, 'gold', rot=(0, -a * 45, 0))
    else:
        for i, (dx, k) in enumerate(((0, .9), (.08, .68), (-.06, .46))):
            m.blob('Stone', dx * w, 0, base + s * (.17 + .30 * i), w * .36 * k, d * .33 * k, s * .19, ('stone', 'grey', 'cream')[i])


def clock(m, w, d, h, o):
    f, face = o.c or 'gold', o.a or 'cream'
    if o.table:
        m.box('ClockBody', 0, 0, .02, w * .9, d * .3, h * .94, f)
        m.box('ClockFoot', 0, 0, 0, w, d * .5, .03, 'walnut')
        m.box('ClockFace', 0, -d * .16, h * .16, w * .72, .02, h * .68, face, soft=0)
        y, r, z = -d * .175, w * .32, h * .5
    elif o.square:
        m.box('ClockBody', 0, 0, .25, w, .06, w, f)
        m.box('ClockFace', 0, -.03, .25 + w * .07, w * .86, .02, w * .86, face, soft=0)
        y, r, z = -.045, w * .42, .25 + w / 2
    else:
        z = o.z or w / 2
        r = w / 2
        m.post('ClockBody', 0, 0, z, r, .08, f, axis='y', sides=12)
        m.post('ClockFace', 0, -.035, z, r * .84, .04, face, axis='y', sides=12)
        y, r = -.06, r * .8
    for k in range(4):
        a = math.radians(90 * k)
        m.box('Mark', math.sin(a) * r * .8, y, z + math.cos(a) * r * .8 - r * .08, r * .10, .012, r * .16, 'dark', rot=(0, 90 * k, 0), soft=0)
    m.box('HandHour', r * .16, y - .008, z - r * .08, r * .11, .012, r * .46, 'dark', rot=(0, 50, 0), soft=0)
    m.box('HandMinute', 0, y - .012, z - r * .05, r * .08, .012, r * .72, 'coral', soft=0)


def screen(m, w, d, h, o):
    """TVs, whiteboards, projector screens, dividers."""
    c = o.c or 'white'
    z = 0
    if o.legs:
        for sx in (-1, 1):
            m.box('Foot', sx * w * .40, 0, 0, .08, max(d, .42) if o.legs != 'thin' else d, .07, 'charcoal')
            m.box('Post', sx * w * .40, 0, .05, .06, .06, h * .4, 'charcoal')
        z = h * (.32 if h > 1.3 else .24)
    y = 0
    if o.kind == 'tv':
        m.box('ScreenCase', 0, y, z, w, .08, h - z, 'black')
        m.box('ScreenGlow', 0, y - .04, z + .05, w - .10, .02, h - z - .10, 'navy')
        for i, (x, cc) in enumerate(((-.24, 'coral'), (0, 'mustard'), (.24, 'mint'))):
            m.box('ScreenTile', x * w, y - .052, z + (h - z) * .22, w * .18, .012, (h - z) * (.3 + .1 * i), cc, soft=0)
        if not o.legs:
            m.box('WallMount', 0, .045, z + h * .3, w * .3, .04, h * .4, 'charcoal')
        return
    if o.kind == 'board':
        m.box('Frame', 0, y, z, w, .06, h - z, 'steel')
        m.box('Board', 0, y - .012, z + .05, w - .10, .05, h - z - .10, 'white')
        for i, (bz, bw, cc) in enumerate(((.68, .5, 'coral'), (.52, .34, 'teal'), (.36, .42, 'navy'))):
            m.box('Scribble', -w * .12, y - .04, z + (h - z) * bz, w * bw, .012, .03, cc, soft=0)
        m.box('PenTray', 0, y - .06, z, w * .7, .08, .035, 'steel')
        for i, x in enumerate((-.12, 0, .12)):
            m.box('Pen', x, y - .06, z + .035, .10, .02, .02, ('coral', 'teal', 'navy')[i], soft=0)
        return
    if o.kind == 'projector':
        m.box('Housing', 0, y, h - .11, w, .08, .11, 'charcoal')
        m.box('Screen', 0, y, z + .06, w * .94, .025, h - z - .15, 'white')
        m.box('Weight', 0, y, z, w * .96, .05, .06, 'charcoal')
        for i, x in enumerate(rows(4, w * .5)):
            m.box('Chart', x, y - .016, z + h * .2, w * .08, .012, h * (.14 + .10 * i), ('coral', 'mustard', 'teal', 'navy')[i], soft=0)
        return
    n = int(o.n or 3)
    pw = w / n
    for i, x in enumerate(rows(n, w)):
        dy = min(d * .30, pw * .08) * (-1 if i % 2 else 1) if d > .15 else 0
        turn = (9 if i % 2 else -9) if d > .15 else 0
        if o.kind == 'slats':
            m.box('Frame', x, dy, 0, pw * .98, .06, .10, o.f or 'walnut', rot=(0, 0, turn))
            m.box('FrameTop', x, dy, h - .08, pw * .98, .06, .08, o.f or 'walnut', rot=(0, 0, turn))
            k = max(3, round(pw / .13))
            for sx in rows(k, pw * .92, x):
                m.box('Slat', sx, dy + (sx - x) * math.tan(math.radians(turn)), .08, .05, .05, h - .14, c)
        elif o.kind == 'glass':
            m.box('Frame', x, dy, 0, pw * .98, .06, .12, o.f or 'gold', rot=(0, 0, turn))
            m.box('FrameTop', x, dy, h - .08, pw * .98, .06, .08, o.f or 'gold', rot=(0, 0, turn))
            m.box('Glass', x, dy, .12, pw * .90, .03, h - .20, 'glass', rot=(0, 0, turn))
            for sx in (-1, 1):
                m.box('Stile', x + sx * pw * .46, dy + sx * pw * .46 * math.tan(math.radians(turn)), 0, .06, .06, h, o.f or 'gold')
        else:
            m.box('Panel', x, dy, .06, pw * .97, .06, h - .06, (c, o.a or c)[i % 2], rot=(0, 0, turn))
            m.box('PanelBand', x, dy, h * .62, pw * .98, .07, .06, 'gold', rot=(0, 0, turn))
            m.box('PanelFoot', x, dy, 0, pw * .5, max(.12, d * .5), .06, 'charcoal')


def curtain(m, w, d, h, o):
    c, a = o.c or 'coral', o.a or o.c or 'coral'
    m.box('Rail', 0, .0, h - .07, w, .05, .05, 'gold')
    for sx in (-1, 1):
        m.blob('Finial', sx * (w / 2 - .03), 0, h - .045, .045, .045, .045, 'gold', 0)
    n = 5
    for side, sx in (('L', -1), ('R', 1)):
        half = w * (.46 if o.sheer else .36)
        x0 = sx * (w / 2 - half / 2 - .04)
        for i, x in enumerate(rows(n, half, x0)):
            m.box(f'MOV_CurtainPanel_{side}_{i}', x, (.014 if i % 2 else -.014), .02, half / n, .042, h - .10,
                  (c, a)[i % 2], pivot=(sx * w / 2, 0, h - .05))
        if not o.sheer:
            m.box(f'TieBack_{side}', x0, 0, h * .40, half * 1.03, .075, .07, 'gold')


# --- garden ----------------------------------------------------------------------------

def _pot(m, w, h, c, x=0.0, y=0.0):
    m.box('Pot', x, y, 0, w * .82, w * .82, h * .86, c, top=1.16)
    m.box('PotRim', x, y, h * .80, w, w, h * .20, c)
    m.box('Soil', x, y, h * .97, w * .82, w * .82, h * .05, 'soil')


def plant(m, w, d, h, o):
    c = o.c or 'terracotta'
    kind = o.kind or 'bush'
    pot_h = h * (.32 if kind != 'low' else .42)
    pot_w = min(w * .62, .46)
    if o.box:
        m.box('PlanterBox', 0, 0, 0, w, d, pot_h, c)
        m.box('PlanterRim', 0, 0, pot_h - .06, w * 1.0, d * 1.0, .07, o.a or 'cream')
        m.box('Soil', 0, 0, pot_h - .02, w * .86, d * .8, .04, 'soil')
        n = max(3, round(w / .24))
        for i, x in enumerate(rows(n, w * .86)):
            m.blob('Foliage', x, (.05 if i % 2 else -.04), pot_h + (h - pot_h) * .42, w / n * .72, d * .42, (h - pot_h) * (.52 + .06 * (i % 2)), ('leaf', 'green')[i % 2])
            m.blob('Bloom', x, -d * .30, pot_h + (h - pot_h) * .62, .06, .06, .06, ('coral', 'mustard', 'pink')[i % 3], 0)
        return
    _pot(m, pot_w, pot_h, c)
    top = h - pot_h
    if kind == 'tree':
        m.post('Trunk', 0, 0, pot_h, .05, top * .45, 'walnut', top=.8)
        for x, y, z, r in ((0, 0, .74, .40), (-.18, .10, .56, .28), (.19, -.06, .58, .29), (.02, -.17, .50, .24)):
            m.blob('Foliage', x * w, y * w, pot_h + top * z, r * w, r * w, top * r * .64, ('green', 'leaf')[int(z * 100) % 2])
    elif kind == 'fan':
        for i in range(8):
            a = i * 45
            lean = 34 if i % 2 else 16
            r = math.radians(a)
            m.blob('Leaf', math.cos(r) * w * (.24 if i % 2 else .12), math.sin(r) * w * (.24 if i % 2 else .12),
                   pot_h + top * (.40 if i % 2 else .52), w * .10, w * .045, top * (.40 if i % 2 else .47),
                   ('green', 'leaf')[i % 2], 1, rot=(0, lean, a))
    elif kind == 'flowers':
        m.blob('Foliage', 0, 0, pot_h + top * .30, w * .36, w * .36, top * .34, 'leaf')
        for i in range(9):
            r = math.radians(i * 40)
            k = .30 if i % 3 else .10
            m.blob('Bloom', math.cos(r) * w * k, math.sin(r) * w * k, pot_h + top * (.62 + .10 * (i % 3)), w * .12, w * .12, top * .13,
                   ('coral', 'pink', 'mustard', 'white', 'lilac')[i % 5], 1 if w > .5 else 0)
    else:
        for x, y, z, r in ((0, 0, .62, .38), (-.2, .08, .38, .27), (.2, .04, .36, .28), (0, -.2, .34, .26)):
            m.blob('Foliage', x * w, y * w, pot_h + top * z, r * w, r * w, top * r, ('green', 'leaf')[int(z * 100) % 2])


def tree(m, w, d, h, o):
    m.post('Trunk', 0, 0, 0, w * .09, h * .48, 'wood', top=.72)
    for sx in (-1, 1):
        m.box('Branch', sx * w * .10, 0, h * .36, w * .05, w * .05, h * .20, 'wood', rot=(0, sx * 38, 0))
    r = w / 2
    clumps = ((0, 0, .80, .74), (-.42, .10, .62, .54), (.42, -.06, .60, .56), (.05, .42, .60, .52), (-.02, -.44, .58, .50))
    for i, (x, y, z, k) in enumerate(clumps):
        m.blob('Foliage', x * r, y * r, h * z, r * k, r * k, h * .20 * (k + .28), ('green', 'leaf', 'green', 'leaf', 'olive' if not o.blossom else 'green')[i], 1)
    if o.blossom:
        for i in range(8):
            a = math.radians(i * 45)
            m.blob('Blossom', math.cos(a) * r * .70, math.sin(a) * r * .70, h * (.62 + .12 * (i % 3)), r * .12, r * .12, r * .12, ('pink', 'white')[i % 2], 0)


def hedge(m, w, d, h, o):
    def leg(name, x, y, lw, ld, c):
        m.box(name, x, y, h * .06, lw, ld, h * .90, c, soft=.06)
        n = max(2, round(max(lw, ld) / .34))
        for i, t in enumerate(rows(n, (max(lw, ld)) * .9)):
            px, py = (x + t, y) if lw >= ld else (x, y + t)
            m.box('Clump', px, py, h * (.12 + .04 * (i % 2)), min(lw, .30) if lw >= ld else lw * 1.05, ld * 1.05 if lw >= ld else min(ld, .30), h * (.84 - .02 * (i % 2)), ('green', 'leaf')[i % 2], soft=.05)
    if o.corner:
        leg('HedgeLeg_A', -.21, 0 + .0, w, .42, 'leaf')
        leg('HedgeLeg_B', -.21 - w / 2 + .21, .42 + .10, .42, d - .42, 'leaf')
        m.box('SoilA', -.21, 0, 0, w, .44, h * .08, 'soil')
        m.box('SoilB', -.21 - w / 2 + .21, .52, 0, .44, d - .42, h * .08, 'soil')
        return
    m.box('Soil', 0, 0, 0, w, d, h * .08, 'soil')
    leg('HedgeBody', 0, 0, w * .98, d * .92, 'leaf')


def street_lamp(m, w, d, h, o):
    m.box('Foot', 0, 0, 0, w, d, .16, 'charcoal')
    m.post('Base', 0, 0, .16, w * .28, .30, 'slate', top=.7)
    m.post('Pole', 0, 0, .44, .045, h - 1.02, 'charcoal')
    m.post('Collar', 0, 0, h - .62, .09, .06, 'gold')
    m.box('Lantern', 0, 0, h - .56, w * .62, d * .62, .36, 'glow', top=1.2)
    for sx in (-1, 1):
        for sy in (-1, 1):
            m.box('LanternBar', sx * w * .34, sy * d * .34, h - .57, .035, .035, .38, 'charcoal')
    m.box('LanternRoof', 0, 0, h - .20, w * .96, d * .96, .14, 'charcoal', top=.4)
    m.blob('Finial', 0, 0, h - .04, .035, .035, .04, 'gold', 0)


def bollard(m, w, d, h, o):
    m.post('Foot', 0, 0, 0, w * .5, .06, 'charcoal')
    m.post('Post', 0, 0, .05, w * .34, h * .76, 'slate')
    m.post('Band', 0, 0, h * .60, w * .37, h * .12, 'mustard' if not o.c else o.c)
    m.post('Light', 0, 0, h * .80, w * .32, h * .10, 'glow')
    m.post('Cap', 0, 0, h * .90, w * .40, h * .10, 'charcoal', top=.7)


def bike_rack(m, w, d, h, o):
    m.box('BaseRail', 0, 0, 0, w, .10, .06, 'charcoal')
    for sx in (-1, 1):
        m.box('Foot', sx * (w / 2 - .06), 0, 0, .10, d, .07, 'charcoal')
    for i, x in enumerate(rows(4, w * .9)):
        c = ('coral', 'mustard', 'teal', 'sky')[i]
        m.box(f'RackLoop_{i}', x, 0, h - .06, .05, d * .8, .06, c)
        for sy in (-1, 1):
            m.box(f'RackLoopSide_{i}', x, sy * d * .37, .05, .05, .05, h - .08, c)


def parasol(m, w, d, h, o):
    m.box('Base', 0, 0, 0, w * .4, d * .5, .10, 'stone')
    m.post('Pole', 0, 0, .10, .035, h - .20, 'oak')
    r = min(w, d) * .5
    m.post('Canopy', 0, 0, h * .66, r, h * .22, o.c or 'coral', top=.28)
    m.post('CanopyRim', 0, 0, h * .60, r * 1.02, h * .07, 'white')
    m.post('CanopyTop', 0, 0, h * .87, r * .30, h * .07, 'white', top=.4)
    m.blob('Finial', 0, 0, h - .03, .03, .03, .03, 'gold', 0)


def lifeguard(m, w, d, h, o):
    m.legs(w, d, h * .52, .08, 'white')
    m.box('Deck', 0, 0, h * .50, w, d, .07, 'white')
    m.box('SeatBack', 0, d * .40, h * .55, w * .9, .08, h * .42, 'red')
    m.box('Seat', 0, .05, h * .55, w * .8, d * .55, .14, 'red')
    for sx in (-1, 1):
        m.box('Arm', sx * w * .44, 0, h * .74, .07, d * .8, .06, 'white')
    for k in range(3):
        m.box('Rung', 0, -d * .46, h * (.10 + .13 * k), w * .7, .06, .05, 'oak')
    m.post('LifeRing', w * .30, -d * .48, h * .40, h * .11, .05, 'coral', axis='y')
    m.post('LifeRingHole', w * .30, -d * .49, h * .40, h * .055, .05, 'white', axis='y')


# --- furniture-sized one-offs ---------------------------------------------------------------

def rug(m, w, d, h, o):
    c, a = o.c or 'coral', o.a or 'cream'
    m.box('Rug', 0, 0, 0, w, d, h * .7, a, soft=.01)
    m.box('RugField', 0, 0, h * .1, w * .88, d * .84, h * .75, c, soft=.008)
    m.box('RugInner', 0, 0, h * .2, w * .72, d * .62, h * .75, a, soft=.006)
    m.box('RugCentre', 0, 0, h * .3, w * .66, d * .54, h * .7, o.f or c, soft=.006)
    n = 3 if w > 1.8 else 2
    for x in rows(n, w * .56):
        m.box('Motif', x, 0, h * .42, d * .20, d * .20, h * .58, 'mustard', rot=(0, 0, 45), soft=.004)
    for sx in (-1, 1):
        for y in rows(7, d * .94):
            m.box('Tassel', sx * (w / 2 + .015), y, 0, .05, .03, h * .4, a, soft=0)


def ironing(m, w, d, h, o):
    m.box('Board', 0, 0, h * .14, w * .9, .07, h * .86, 'sky', top=(.6, 1))
    m.box('BoardStripe', 0, -.04, h * .40, w * .62, .02, .10, 'white')
    for sx in (-1, 1):
        m.box('Leg', sx * w * .16, d * .16, 0, .05, .05, h * .8, 'steel', rot=(0, sx * 5, 0))
        m.box('Foot', sx * w * .30, d * .05, 0, .06, d * .8, .05, 'charcoal')
    m.box('IronRest', 0, -d * .24, h * .16, w * .8, d * .34, .035, 'steel')
    m.box('Iron', 0, -d * .24, h * .16 + .035, w * .5, d * .26, .09, 'coral', top=(.6, .8))


def luggage_stand(m, w, d, h, o):
    rack_h = h * (.62 if o.bag else .92)
    for sy in (-1, 1):
        m.box('CrossLegA', 0, sy * d * .40, 0, w * .86, .05, .05, 'walnut', rot=(0, 30, 0), soft=.01)
        m.box('CrossLegB', 0, sy * d * .40 - sy * .05, 0, w * .86, .05, .05, 'walnut', rot=(0, -30, 0), soft=.01)
        m.box('TopRail', 0, sy * d * .40, rack_h - .05, w * .9, .06, .06, 'walnut')
    m.settle()
    for i, x in enumerate(rows(4, w * .84)):
        m.box('Strap', x, 0, rack_h - .01, w * .12, d * .92, .025, ('coral', 'cream')[i % 2])
    if o.bag:
        suitcase(m, w * .74, d * .7, h - rack_h - .015, o.at(0, 0, rack_h + .015))


def suitcase(m, w, d, h, o):
    x, y, z = o.x or 0, o.y or 0, o.z or 0
    c, a = o.c or 'coral', o.a or 'cream'
    if o.kind == 'duffel':
        m.wheels(w * .6, d * .5, .035)
        m.post('Bag', 0, 0, .06 + h * .30, h * .30, w * .94, c, axis='x')
        for sx in (-1, 1):
            m.post('Strap', sx * w * .22, 0, .06 + h * .30, h * .31, .05, a, axis='x')
        for sx in (-1, 1):
            m.box('GripPost', sx * w * .20, 0, h * .60, .035, .035, h * .34, 'dark')
        m.box('Grip', 0, 0, h * .92, w * .46, .05, h * .08, 'dark')
        m.box('Pocket', 0, -h * .29, h * .22, w * .42, .05, h * .24, a)
        return
    if o.kind == 'garment':
        m.wheels(w * .5, d * .5, .035)
        m.box('Bag', 0, 0, .05, w * .9, d * .62, h * .82, c, top=(.72, .9))
        m.box('Zip', 0, -d * .32, .12, .03, .02, h * .66, 'gold', soft=0)
        m.box('Band', 0, 0, h * .36, w * .88, d * .66, .05, a)
        m.box('HookStem', 0, 0, h * .86, .035, .035, h * .11, 'steel')
        m.box('Hook', .03, 0, h * .96, .10, .035, .035, 'steel')
        return
    upright = h > w * .8 and z == 0
    if upright:
        m.wheels(w * .66, d * .6, .04)
        z = .06
        body = h * .74
        for sx in (-1, 1):
            m.box('PullPost', sx * w * .20, d * .18, z + body - .02, .03, .03, h - z - body, 'steel')
        m.box('PullGrip', 0, d * .18, h - .05, w * .48, .05, .05, 'charcoal')
    else:
        body = h * .84
        m.box('Grip', x, y, z + body, w * .28, .05, h - body, 'dark')
    m.box('Case', x, y, z, w, d * .92, body, c)
    for t in (-.28, 0, .28) if upright else (-.30, .30):
        m.box('Ridge', x + t * w, y, z + body * .06, w * .10, d * .98, body * .88, a if not upright else c)
    if upright:
        m.box('Sticker', w * .12, -d * .50, z + body * .56, w * .2, .015, w * .2, 'mustard', rot=(0, 14, 0), soft=0)


def piano(m, w, d, h, o):
    m.box('Case', 0, .10, .38, w, d * .82, .28, 'black')
    m.box('CaseTail', w * .14, d * .42, .38, w * .7, d * .22, .28, 'black')
    m.box('KeyShelf', 0, -d * .36, .36, w * .96, d * .24, .14, 'black')
    m.box('Keys', 0, -d * .38, .50, w * .84, d * .16, .03, 'white')
    for i, x in enumerate(rows(12, w * .8)):
        if i % 4 != 3:
            m.box('BlackKey', x, -d * .35, .53, .035, d * .09, .02, 'black', soft=0)
    m.box('Lid', -.02, .16, .66, w * .96, d * .74, .05, 'charcoal', rot=(0, -10, 0))
    m.box('MusicStand', 0, -d * .20, .66, w * .4, .04, .20, 'black', rot=(-12, 0, 0))
    m.box('SheetMusic', 0, -d * .23, .69, w * .28, .02, .15, 'cream', rot=(-12, 0, 0))
    m.legs(w * .94, d * .82, .38, .10, 'black', inset=.03)
    m.box('Pedals', 0, 0, .04, .14, .12, .04, 'gold')


def fireplace(m, w, d, h, o):
    m.box('Hearth', 0, -.02, 0, w, d, .08, 'charcoal')
    for sx in (-1, 1):
        m.box('Jamb', sx * (w / 2 - .20), .04, .08, .34, d * .78, h - .26, 'cream')
        m.box('JambPanel', sx * (w / 2 - .20), -d * .36, .16, .20, .04, h - .44, 'white')
    m.box('Lintel', 0, .04, h - .34, w * .9, d * .78, .18, 'cream')
    m.box('Mantel', 0, 0, h - .13, w, d, .10, 'walnut')
    m.box('Firebox', 0, d * .22, .08, w * .6, d * .4, h - .42, 'black')
    for i, x in enumerate((-.12, .12)):
        m.post('Log', x * .8, .0, .14 + i * .03, .05, .5, 'wood', axis='x')
    for i, x in enumerate(rows(5, w * .4)):
        m.blob('Flame', x, .02, .28 + .05 * (i % 2), .07, .05, .13 + .05 * (i % 2), ('orange', 'mustard')[i % 2], 0)
    m.box('MantelClock', 0, 0, h - .03, .14, .10, .03, 'gold')


def stage(m, w, d, h, o):
    m.box('StageSkirt', 0, 0, 0, w * .96, d * .96, h * .72, 'burgundy')
    for i, x in enumerate(rows(3, w)):
        for y in rows(2, d):
            m.box('StageDeck', x, y, h * .70, w / 3 - .012, d / 2 - .012, h * .30, ('oak', 'wood')[i % 2])
    m.box('StageEdge', 0, -d / 2 + .02, h * .60, w, .05, h * .16, 'gold')


def dance(m, w, d, h, o):
    n = max(2, round(w / .45))
    k = max(1, round(d / .45))
    m.box('DanceBase', 0, 0, 0, w, d, h * .55, 'charcoal')
    for i, x in enumerate(rows(n, w * .96)):
        for j, y in enumerate(rows(k, d * .96)):
            m.box('DanceTile', x, y, h * .5, w * .96 / n - .02, d * .96 / k - .02, h * .5, ('coral', 'sky', 'mustard', 'lilac')[(i + j * 2) % 4], soft=.01)
    if o.trim:
        m.box('EdgeRamp', 0, -d / 2 + .06, 0, w, .12, h * .9, 'gold', top=(1, .4))


def wheelchair(m, w, d, h, o):
    for sx in (-1, 1):
        x = sx * w * .30
        m.post('MOV_Wheel_' + ('R' if sx < 0 else 'L'), x, d * .12, .29, .29, .05, 'charcoal', axis='x', pivot=(x, d * .12, .29))
        m.post('Hub', x, d * .12, .29, .20, .06, 'steel', axis='x')
        m.post('Axle', x, d * .12, .29, .06, .08, 'coral', axis='x')
        m.post('Caster', sx * w * .22, -d * .34, .08, .08, .04, 'black', axis='x')
        m.box('ArmPad', sx * w * .30, -.02, .62, .07, d * .55, .05, 'charcoal')
        m.box('BackPost', sx * w * .24, d * .34, .42, .04, .04, h - .46, 'steel')
        m.box('PushGrip', sx * w * .24, d * .42, h - .07, .05, .16, .05, 'coral')
        m.box('FootPlate', sx * w * .13, -d * .46, .10, w * .22, .16, .03, 'steel')
        m.box('FootPost', sx * w * .20, -d * .40, .12, .035, .035, .32, 'steel')
    m.box('Seat', 0, -.02, .42, w * .50, d * .62, .09, 'blue')
    m.box('Backrest', 0, d * .32, .52, w * .48, .07, h * .40, 'blue')


def walker(m, w, d, h, o):
    for sx in (-1, 1):
        for sy in (-1, 1):
            m.box('Leg', sx * w * .42, sy * d * .40, .06, .045, .045, h - .12, 'steel', rot=(-sy * 4, 0, 0))
        m.post('Wheel', sx * w * .42, -d * .43, .06, .06, .045, 'black', axis='x')
        m.box('RubberFoot', sx * w * .42, d * .43, 0, .07, .07, .06, 'black')
        m.box('Grip', sx * w * .42, 0, h - .07, .07, d * .86, .06, 'coral')
        m.box('SideBar', sx * w * .42, 0, h * .45, .04, d * .8, .04, 'steel')
    m.box('CrossBar', 0, -d * .38, h * .70, w * .84, .04, .05, 'steel')
    m.box('Seat', 0, 0, h * .50, w * .78, d * .6, .06, 'blue')


def easel(m, w, d, h, o):
    for sx in (-1, 1):
        m.box('FrontLeg', sx * w * .26, -d * .10, 0, .05, .05, h * .98, 'oak', rot=(-4, -sx * 7, 0))
    m.box('BackLeg', 0, d * .24, 0, .05, .05, h * .88, 'oak', rot=(14, 0, 0))
    m.box('Ledge', 0, -d * .24, h * .32, w * .9, .10, .05, 'walnut')
    m.box('Canvas', 0, -d * .20, h * .37, w * .84, .05, h * .52, 'white', rot=(-5, 0, 0))
    m.box('CanvasBlock', -w * .14, -d * .24, h * .48, w * .3, .03, h * .24, 'coral', rot=(-5, 0, 0), soft=0)
    m.box('CanvasBlock', w * .16, -d * .24, h * .56, w * .24, .03, h * .2, 'teal', rot=(-5, 0, 0), soft=0)


def speaker(m, w, d, h, o):
    m.box('Stand', 0, 0, 0, w * .7, d * .8, .06, 'charcoal')
    m.post('Pole', 0, 0, .05, .035, h * .4, 'charcoal')
    m.box('Cabinet', 0, 0, h * .36, w, d, h * .64, 'black')
    m.post('Woofer', 0, -d / 2, h * .54, min(w * .34, h * .16), .05, 'slate', axis='y')
    m.post('Cone', 0, -d / 2 - .02, h * .54, min(w * .18, h * .09), .05, 'coral', axis='y')
    m.post('Tweeter', 0, -d / 2, h * .84, min(w * .18, h * .08), .05, 'mustard', axis='y')


def printer(m, w, d, h, o):
    m.box('Cabinet', 0, 0, 0, w * .84, d * .92, h * .52, 'slate')
    for z in (.06, .29):
        m.box('PaperDrawer', 0, -d * .45, h * z, w * .74, .05, h * .20, 'grey')
        m.box('DrawerPull', 0, -d * .48, h * (z + .10), w * .3, .03, .03, 'charcoal')
    m.box('Printer', 0, 0, h * .52, w, d, h * .28, 'white')
    m.box('Outlet', 0, -d / 2, h * .58, w * .6, .04, h * .08, 'black')
    m.box('Paper', 0, -d * .52, h * .58, w * .44, d * .24, .015, 'cream', soft=0)
    m.box('ScannerLid', 0, .02, h * .80, w * .96, d * .9, h * .12, 'charcoal')
    m.box('TouchPanel', w * .30, -d * .40, h * .90, w * .28, d * .2, h * .10, 'screen', rot=(20, 0, 0))


def monitor(m, w, d, h, o):
    m.box('StandFoot', 0, .02, 0, w * .40, d * .7, .03, 'charcoal')
    m.box('StandPost', 0, d * .18, .02, w * .10, .05, h * .4, 'charcoal')
    _screen(m, 'Monitor', 0, 0, h * .28, w, h * .72)
    for i, (z, bw) in enumerate(((.78, .5), (.64, .34), (.50, .42))):
        m.box('ScreenLine', -w * .10, -.036, h * z, w * bw, .012, h * .05, ('mint', 'mustard', 'white')[i], soft=0)
    if o.keys:
        m.box('Keyboard', 0, -d * .52, 0, w * .7, d * .34, .025, 'white')


def av_rack(m, w, d, h, o):
    m.box('Frame', 0, 0, .04, w, d, h - .04, 'black')
    m.box('Foot', 0, 0, 0, w * .9, d * .9, .05, 'charcoal')
    for k in range(6):
        z = .12 + (h - .24) * k / 6
        m.box('Unit', 0, -d / 2, z, w * .9, .05, (h - .24) / 6 - .03, ('slate', 'charcoal')[k % 2])
        for i, x in enumerate(rows(5, w * .7)):
            m.box('Light', x, -d / 2 - .03, z + .08, .05, .02, .04, ('green', 'mustard', 'coral', 'sky', 'mint')[(i + k) % 5], soft=0)


def button_panel(m, w, d, h, o):
    """Lift call panels, indicators and wall switches on a short pedestal."""
    m.box('Backing', 0, d * .2, 0, w * .9, d * .5, h, o.c or 'cream')
    m.box('Plinth', 0, 0, 0, w, d, .10, 'stone')
    y = d * .2 - d * .25
    m.box('Plate', 0, y - .01, h * .36, w * .56, .04, h * .52, 'steel')
    if o.kind == 'indicator':
        m.box('Readout', 0, y - .035, h * .46, w * .44, .03, h * .32, 'black')
        _icon(m, 'arrow' if o.side else 'number', 0, y - .058, h * .62, min(w * .34, h * .26), 'coral')
    else:
        for i, z in enumerate((.50, .68)):
            m.post('Button', 0, y - .04, h * z, min(.055, h * .07), .04, ('glow', 'coral')[i], axis='y')


def bracket(m, w, d, h, o):
    m.box('Stand', 0, d * .2, 0, w * .16, .08, h * .5, 'charcoal')
    m.box('Foot', 0, 0, 0, w * .8, d * .8, .06, 'charcoal')
    m.box('ExitSign', 0, 0, h * .48, w, .08, h * .52, 'green')
    _icon(m, 'exit', -w * .20, -.05, h * .74, h * .40, 'white')
    _icon(m, 'arrow', w * .22, -.05, h * .74, h * .40, 'white')


def entrance(m, w, d, h, o):
    """Free-standing door frames, thresholds and floor strips."""
    if o.kind == 'frame':
        for sx in (-1, 1):
            m.box('Jamb', sx * (w / 2 - .09), 0, 0, .18, d, h, 'gold')
        m.box('Head', 0, 0, h - .22, w, d, .22, 'gold')
        m.box('Indicator', 0, -d / 2, h - .17, .3, .04, .12, 'black')
        m.box('Sill', 0, 0, 0, w - .3, d, .03, 'steel')
        return
    if o.kind == 'strip':
        for i, y in enumerate(rows(3, d)):
            m.box('Strip', 0, y, 0, w, d / 3 - .01, h * (.05 if i != 1 else .07), ('oak', 'gold', 'stone')[i])
        for sx in (-1, 1):
            m.box('Post', sx * w * .44, 0, 0, .07, .07, h * .92, 'gold')
            m.blob('Knob', sx * w * .44, 0, h * .95, .055, .055, .05, 'gold')
        m.box('Sample', 0, d * .3, h * .3, w * .7, .05, h * .5, 'cream')
        return
    m.box('Sill', 0, 0, 0, w, d, .08, 'stone')
    m.box('SillPlate', 0, 0, .07, w * .92, d * .7, .03, 'gold')
    for sx in (-1, 1):
        m.box('Jamb', sx * w * .44, 0, .08, .10, d * .8, h - .08, o.c or 'cream')
    m.box('Head', 0, 0, h - .14, w, d * .9, .14, o.c or 'cream')


def glass_rack(m, w, d, h, o):
    m.wheels(w * .7, d * .7, .06)
    n = max(3, round(h / .34))
    for k in range(n):
        z = .13 + (h - .16) * k / n
        m.box('Crate', 0, 0, z, w * .94, d * .94, (h - .16) / n * .42, ('blue', 'coral')[k % 2])
        for i, x in enumerate(rows(3, w * .78)):
            for y in rows(2, d * .7):
                m.post('Glass', x, y, z + (h - .16) / n * .38, w * .07, (h - .16) / n * .42, 'sky', top=1.2)


def tray_stand(m, w, d, h, o):
    for sy in (-1, 1):
        m.box('CrossLegA', 0, sy * d * .30, 0, .05, .05, h * .86, 'walnut', rot=(0, 27, 0))
        m.box('CrossLegB', 0, sy * d * .30 - sy * .05, 0, .05, .05, h * .86, 'walnut', rot=(0, -27, 0))
    m.settle()
    low = h * .80
    m.box('Tray', 0, 0, low, w, d, .035, 'oak')
    m.post('Plate', -w * .18, 0, low + .035, d * .24, .02, 'white')
    m.post('Cloche', -w * .18, 0, low + .055, d * .21, h - low - .08, 'steel', top=.45)
    m.post('Glass', w * .26, 0, low + .035, .035, h - low - .06, 'coral', top=1.2)


def bus_tub(m, w, d, h, o):
    m.legs(w, d, h * .70, .05, 'steel')
    m.box('Shelf', 0, 0, h * .30, w * .9, d * .86, .04, 'steel')
    m.box('Tub', 0, 0, h * .64, w * .94, d * .9, h * .24, 'slate', top=1.05)
    for i, x in enumerate(rows(3, w * .7)):
        m.post('Plate', x, 0, h * .84, w * .14, .025, 'white', rot=(0, 60, 0))
        m.post('Cup', x, -d * .2, h * .84, .04, h * .14, ('coral', 'mustard', 'teal')[i])


def kettle(m, w, d, h, o):
    m.box('Table', 0, 0, 0, w, d, h * .52, 'wood')
    m.box('TableTop', 0, 0, h * .50, w * 1.0, d * 1.0, .05, 'cream')
    z = h * .50 + .05
    n = int(o.n or 1)
    for i, x in enumerate(rows(n, w * .9)):
        r = min(w / n, d) * .34
        s = h - z
        if o.kind == 'toaster':
            m.box('Toaster', x, 0, z, r * 1.9, d * .56, s * .80, 'coral' if i % 2 == 0 else 'mint')
            m.box('Toast', x, 0, z + s * .72, r * 1.2, .035, s * .28, 'mustard')
            m.box('Lever', x + r, 0, z + s * .4, .04, .05, .05, 'charcoal')
        elif o.kind == 'hob':
            m.box('Hob', x, 0, z, r * 2.2, d * .8, s * .20, 'black')
            m.post('Coil', x, 0, z + s * .20, r * .7, .012, 'coral')
            m.post('Pan', x, 0, z + s * .22, r * .7, s * .5, 'steel')
            m.box('PanGrip', x, -d * .36, z + s * .48, .04, d * .3, .04, 'charcoal')
        elif o.kind == 'heat':
            m.box('Arm', x, d * .2, z, .06, .06, s * .9, 'gold')
            m.box('ArmTop', x, 0, z + s * .84, .06, d * .5, .06, 'gold')
            m.post('Shade', x, -d * .10, z + s * .46, r * .9, s * .38, 'coral', top=.4)
            m.post('Plate', x, -d * .10, z, r * .9, .03, 'white')
        elif o.kind == 'chafing':
            m.box('Pan', x, 0, z + s * .20, r * 2.4, d * .74, s * .30, 'steel')
            m.box('Lid', x, 0, z + s * .50, r * 2.4, d * .74, s * .36, 'steel', top=(.86, .5))
            m.box('LidGrip', x, 0, z + s * .86, r, .05, s * .14, 'gold')
            m.post('Burner', x, 0, z, r * .3, s * .18, 'coral')
        else:
            m.post('Kettle', x, 0, z, r, s * .62, 'charcoal', top=1.1)
            m.post('Lid', x, 0, z + s * .62, r * 1.12, s * .14, 'steel', top=.6)
            m.blob('Knob', x, 0, z + s * .84, .03, .03, .03, 'coral', 0)
            m.box('Ladle', x + r * .7, 0, z + s * .5, .03, .03, s * .5, 'steel', rot=(0, 14, 0))


def grinder(m, w, d, h, o):
    m.box('Stand', 0, 0, 0, w, d, h * .5, 'wood')
    m.box('StandTop', 0, 0, h * .48, w, d, .05, 'cream')
    for i, x in enumerate(rows(2, w * .8)):
        z = h * .48 + .05
        s = h - z
        m.box('Grinder', x, .04, z, w * .28, d * .5, s * .55, ('coral', 'charcoal')[i])
        m.post('Hopper', x, .04, z + s * .55, w * .10, s * .36, 'walnut', top=1.5)
        m.post('HopperLid', x, .04, z + s * .91, w * .16, s * .09, 'charcoal')
        m.box('Spout', x, -d * .24, z + s * .30, w * .10, d * .16, s * .1, 'steel')


def handle_tray(m, w, d, h, o):
    m.box('TopTray', 0, 0, h * .60, w, d, h * .14, 'charcoal')
    m.box('LowTray', 0, 0, 0, w, d, h * .14, 'charcoal')
    for sx in (-1, 1):
        for sy in (-1, 1):
            m.box('Post', sx * w * .44, sy * d * .42, h * .1, .02, .02, h * .55, 'steel')
    for i, z in enumerate((.14, .74)):
        m.box('Papers', 0, 0, h * z, w * .84, d * .82, h * .20, ('white', 'cream')[i])
        m.box('Folder', w * .06, 0, h * (z + .20), w * .7, d * .74, h * .06, ('coral', 'mustard')[i])
