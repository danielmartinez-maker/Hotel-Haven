"""Pieces that appear once or twice and need their own shape."""
from __future__ import annotations

from .fixtures import _icon, suitcase
from .furnishings import rows


def headboard(m, w, d, h, o):
    c, n = o.c or 'teal', 4 if o.lux else 3
    m.box('Back', 0, d * .30, .10, w, d * .3, h - .10, 'walnut')
    for sx in (-1, 1):
        m.box('Leg', sx * (w / 2 - .08), d * .2, 0, .10, d * .5, h * .5, 'walnut')
    for i, x in enumerate(rows(n, w * .94)):
        for j in range(2):
            m.box('Pad', x, 0, h * (.30 + .33 * j), w * .94 / n - .015, d * .4, h * .32, c, soft=.03)
            if o.lux:
                m.blob('Button', x, -d * .21, h * (.46 + .33 * j), .018, .015, .018, 'gold', 0)
    if o.lux:
        m.box('Crest', 0, d * .25, h - .05, w * .5, d * .42, .05, 'gold')
    m.box('Shelf', 0, -d * .1, h * .22, w * .96, d * .7, .05, 'oak')


def ottoman(m, w, d, h, o):
    c = o.c or 'mustard'
    if o.round:
        m.post('Feet', 0, 0, 0, w * .36, .08, 'walnut')
        m.post('Base', 0, 0, .07, w * .48, h * .55, c, sides=10)
        m.post('Cushion', 0, 0, .06 + h * .55, w * .5, h * .45 - .06, 'cream', sides=10, soft=.03)
        m.post('Button', 0, 0, h - .012, .04, .02, 'gold')
        return
    m.legs(w, d, .10, .07, 'walnut')
    m.box('Base', 0, 0, .08, w * .96, d * .96, h * .5, c)
    m.box('Cushion', 0, 0, .08 + h * .5, w, d, h * .5 - .08, c, soft=.03)
    m.box('Throw', w * .15, 0, h * .30, w * .34, d * 1.03, h * .71, 'cream')


def booth(m, w, d, h, o):
    for sx in (-1, 1):
        m.box('SeatBase', sx * w * .33, 0, 0, w * .28, d * .94, .32, 'walnut')
        m.box('SeatCushion', sx * w * .32, 0, .32, w * .28, d * .92, .14, 'coral')
        m.box('BoothBack', sx * (w / 2 - .06), 0, 0, .12, d, h, 'walnut')
        for y in rows(3, d * .92):
            m.box('BackPad', sx * (w / 2 - .15), y, .50, .09, d * .30, h - .56, 'coral', soft=.03)
    top = .72
    m.box('Tabletop', 0, 0, top, w * .36, d * .9, .06, 'cream')
    m.post('Pedestal', 0, 0, 0, .06, top, 'gold')
    m.box('PedestalFoot', 0, 0, 0, w * .2, d * .5, .05, 'charcoal')
    m.post('Lamp', 0, d * .2, top + .06, .05, .12, 'glow', top=.7)


def basket_table(m, w, d, h, o):
    m.legs(w, d, h * .5, .06, 'walnut')
    m.box('Tabletop', 0, 0, h * .48, w, d, .06, 'oak')
    m.box('Cloth', 0, 0, h * .45, w * .5, d * 1.02, .10, 'coral')
    z = h * .48 + .06
    m.box('Basket', 0, 0, z, w * .72, d * .7, .12, 'sand', top=1.12)
    for i, x in enumerate(rows(4, w * .62)):
        m.box('Baguette', x, 0, z + .08, .06, d * .5, h - z - .09, ('mustard', 'wood')[i % 2], rot=(0, (i - 1.5) * 7, 0), soft=.02)


def tap_tower(m, w, d, h, o):
    m.box('DripTray', 0, 0, 0, w, d, .05, 'steel')
    m.post('Column', 0, d * .12, .05, w * .16, h * .52, 'gold')
    m.box('Bar', 0, d * .12, h * .52, w, d * .34, h * .16, 'gold')
    for i, x in enumerate(rows(3, w * .9)):
        m.box('Handle', x, d * .12, h * .68, w * .13, w * .13, h * .32, ('coral', 'mustard', 'teal')[i], top=1.25)
        m.box('Spout', x, -d * .10, h * .44, w * .09, w * .09, h * .10, 'steel')
    m.post('Pint', 0, -d * .18, .05, w * .11, h * .26, 'mustard', top=1.15)
    m.post('Foam', 0, -d * .18, .05 + h * .26, w * .13, .025, 'white')


def ice_bin(m, w, d, h, o):
    m.legs(w, d, h * .34, .06, 'charcoal')
    m.box('Bin', 0, 0, h * .32, w, d * .94, h * .58, 'steel', top=1.0)
    m.box('Rim', 0, 0, h * .86, w * 1.0, d, h * .07, 'slate')
    for i in range(8):
        x, y = w * (-.32 + .21 * (i % 4)), d * (-.18 + .34 * (i // 4))
        m.box('IceCube', x, y, h * .90, .12, .12, h * .09, ('sky', 'white')[i % 2], rot=(0, 0, 17 * i))
    m.box('Scoop', w * .22, 0, h * .94, .10, .22, h * .06, 'coral', rot=(0, 0, 25))


def toilet_rail(m, w, d, h, o):
    for sx in (-1, 1):
        x = sx * (w / 2 - .03)
        for sy in (-1, 1):
            m.box('Post', x, sy * (d / 2 - .03), 0, .05, .05, h - .04, 'steel')
            m.box('RubberFoot', x, sy * (d / 2 - .03), 0, .08, .08, .05, 'black')
        m.box('Rail', x, 0, h - .06, .06, d, .06, 'blue')
        m.box('LowRail', x, 0, h * .4, .04, d * .9, .04, 'steel')
    m.box('BackRail', 0, d / 2 - .03, h - .16, w, .05, .05, 'steel')


def card_station(m, w, d, h, o):
    m.box('Base', 0, 0, 0, w, d, h * .5, 'charcoal', top=(.94, .85))
    m.box('Slot', 0, -d * .24, h * .46, w * .6, .05, h * .08, 'glow')
    m.box('KeyCard', 0, -d * .24, h * .5, w * .36, .015, h * .42, 'teal')
    m.box('Screen', w * .10, d * .20, h * .46, w * .6, .05, h * .54, 'black', rot=(-14, 0, 0))
    m.box('ScreenGlow', w * .10, d * .16, h * .56, w * .5, .02, h * .36, 'sky', rot=(-14, 0, 0), soft=0)


def luggage_marker(m, w, d, h, o):
    m.box('Pad', 0, 0, 0, w, d, .05, 'charcoal')
    m.box('PadInner', 0, 0, .01, w * .88, d * .84, .05, 'mustard')
    m.box('PadCentre', 0, 0, .02, w * .78, d * .70, .05, 'charcoal')
    m.box('Pole', w * .34, d * .30, .05, .06, .06, h * .60, 'gold')
    m.box('Sign', w * .20, d * .30, h * .60, w * .56, .06, h * .40, 'teal')
    _icon(m, 'bag', w * .20, d * .30 - .042, h * .79, h * .28, 'white')
    suitcase(m, w * .30, d * .30, h * .30, o.at(-w * .16, -d * .06, .07))


def roof_drain(m, w, d, h, o):
    m.box('Kerb', 0, 0, 0, w, d, h * .35, 'concrete')
    m.box('Sump', 0, 0, h * .30, w * .8, d * .8, h * .12, 'slate')
    r = min(w, d) * .30
    m.post('Collar', 0, 0, h * .40, r, h * .14, 'charcoal')
    m.post('Dome', 0, 0, h * .54, r * .85, h * .40, 'steel', top=.5)
    for i in range(4):
        m.box('Rib', 0, 0, h * .54, r * 1.8, .03, h * .36, 'charcoal', rot=(0, 0, 45 * i), top=(.55, 1))
    m.post('Cap', 0, 0, h * .92, r * .45, h * .08, 'coral')


def time_clock(m, w, d, h, o):
    m.box('Backplate', 0, d * .38, 0, w, d * .2, h, 'wood')
    m.box('Body', 0, 0, h * .34, w * .86, d * .8, h * .62, 'teal')
    m.post('Face', 0, -d * .42, h * .74, min(w * .30, h * .18), .04, 'cream', axis='y', sides=10)
    m.box('HandHour', .015, -d * .42 - .03, h * .73, .02, .012, h * .09, 'dark', rot=(0, 40, 0), soft=0)
    m.box('HandMinute', 0, -d * .42 - .034, h * .73, .016, .012, h * .14, 'coral', soft=0)
    m.box('Slot', 0, -d * .42, h * .42, w * .56, .03, h * .06, 'black')
    m.box('Card', 0, -d * .30, h * .10, w * .40, .02, h * .34, 'white', soft=0)
    m.box('CardRack', 0, -d * .05, h * .04, w * .7, d * .6, h * .18, 'oak')


def mirror_wall(m, w, d, h, o):
    m.box('Backing', 0, d * .25, 0, w, d * .5, h, 'charcoal')
    for i, x in enumerate(rows(3, w * .98)):
        m.box('MirrorPanel', x, -.005, .08, w * .98 / 3 - .02, d * .5, h - .16, 'mirror')
        for k, t in ((-.18, .42), (-.04, .28)):
            m.box('Shine', x + k * w / 3, -d * .25 - .012, h * .40, w * .02, .01, h * t, 'white', rot=(0, 22, 0), soft=0)
    m.box('BarreRail', 0, -d * .40, h * .48, w * .94, .05, .05, 'oak')
