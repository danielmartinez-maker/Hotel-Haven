"""Blob people: a big soft body, a big round head and stubby limbs."""
from __future__ import annotations


def person(m, w, d, h, o):
    child, elder = o.age == 'child', o.age == 'elder'
    s = h / 1.62
    # Children keep a big head on a small body.
    k = s * (1.16 if child else 1.0)
    skin, shirt, legs = o.skin, o.c, o.legs
    girth = o.girth
    hip, chest, head = 0.46 * s, 0.74 * s, 1.24 * s if not child else 1.18 * s
    for side, sx in (('L', 1), ('R', -1)):
        m.blob(f'UpperLeg_{side}', sx * .115 * s, 0, .30 * s, .105 * s, .115 * s, .15 * s, legs)
        m.blob(f'LowerLeg_{side}', sx * .115 * s, 0, .17 * s, .09 * s, .10 * s, .13 * s, o.shins or legs)
        m.blob(f'Foot_{side}', sx * .12 * s, -.045 * s, .055 * s, .095 * s, .15 * s, .062 * s, o.shoes, square=.8)
    m.blob('Hips', 0, 0, hip, .235 * s * girth, .185 * s * girth, .15 * s, legs, 2)
    m.blob('Spine', 0, 0, .58 * s, .262 * s * girth, .208 * s * girth, .17 * s, shirt, 2)
    m.blob('Chest', 0, 0, chest, .25 * s * girth, .20 * s * girth, .25 * s, shirt, 2, pear=.16)
    for side, sx in (('L', 1), ('R', -1)):
        lift = o.wave and side == 'R'
        turn = 34 if not lift else 118
        m.blob(f'UpperArm_{side}', sx * .275 * s * girth, 0, (.80 if not lift else .90) * s,
               .078 * s, .085 * s, .135 * s, o.sleeve or shirt, rot=(0, -sx * turn, 0))
        m.blob(f'LowerArm_{side}', sx * .345 * s * girth, -.03 * s, (.67 if not lift else 1.02) * s,
               .066 * s, .072 * s, .115 * s, skin if o.short else (o.sleeve or shirt), rot=(18, -sx * turn * .55, 0))
        m.blob(f'Hand_{side}', sx * (.385 if not lift else .415) * s * girth, -.06 * s,
               (.565 if not lift else 1.13) * s, .072 * s, .072 * s, .075 * s, skin)
    m.blob('Head', 0, -.005 * s, head, .235 * k, .215 * k, .225 * k, skin, 2, pear=.06)
    for sx in (-1, 1):
        m.blob(f'Eye_{"R" if sx < 0 else "L"}', sx * .085 * k, -.205 * k, head + .02 * k,
               .022 * k, .016 * k, .032 * k, 'black', 0)
        m.blob(f'Cheek_{"R" if sx < 0 else "L"}', sx * .135 * k, -.178 * k, head - .055 * k,
               .032 * k, .016 * k, .02 * k, 'pink' if skin in ('skin1', 'skin2') else 'terracotta', 0)
    m.blob('Nose', 0, -.222 * k, head - .02 * k, .028 * k, .026 * k, .024 * k, skin, 0)
    if elder and o.hat is None:
        for sx in (-1, 1):
            m.box(f'Glasses_{"R" if sx < 0 else "L"}', sx * .085 * k, -.222 * k, head - .02 * k,
                  .09 * k, .014, .075 * k, 'sky', soft=.01)
    _hair(m, o, head, k)
    _hat(m, o, head, k)
    _outfit(m, o, s, girth)
    for item in o.carry:
        CARRY[item](m, s, girth, o)


def _hair(m, o, head, k):
    c = o.hair
    style = o.cut
    if style == 'bald':
        for sx in (-1, 1):
            m.blob(f'HairSide_{sx}', sx * .21 * k, .05 * k, head + .01 * k, .05 * k, .11 * k, .08 * k, c)
        return
    m.blob('Hair', 0, .035 * k, head + .075 * k, .25 * k, .222 * k, .185 * k, c, 2)
    if o.hat in ('sun', 'chef', 'pillbox', 'helmet', 'peaked', 'cap') and style in ('short', 'quiff'):
        style = 'plain'
    if style == 'short':
        m.blob('HairFringe', .05 * k, -.13 * k, head + .185 * k, .14 * k, .09 * k, .06 * k, c)
    elif style == 'quiff':
        m.blob('HairFringe', 0, -.10 * k, head + .235 * k, .16 * k, .11 * k, .085 * k, c, rot=(15, 0, 0))
    elif style == 'bob':
        m.blob('HairBack', 0, .07 * k, head - .03 * k, .265 * k, .19 * k, .20 * k, c, 1, pear=.12)
        if o.hat is None:
            m.blob('HairFringe', -.05 * k, -.13 * k, head + .175 * k, .15 * k, .09 * k, .06 * k, c)
    elif style == 'long':
        m.blob('HairBack', 0, .10 * k, head - .13 * k, .24 * k, .15 * k, .30 * k, c, 1, pear=.1)
        if o.hat is None:
            m.blob('HairFringe', .04 * k, -.13 * k, head + .18 * k, .16 * k, .09 * k, .06 * k, c)
    elif style == 'bun':
        m.blob('HairBun', 0, .10 * k, head + .27 * k, .11 * k, .11 * k, .10 * k, c)
    elif style == 'tail':
        m.blob('HairTie', 0, .22 * k, head + .10 * k, .055 * k, .055 * k, .055 * k, 'coral', 0)
        m.blob('HairTail', 0, .29 * k, head - .04 * k, .08 * k, .08 * k, .17 * k, c)
    if o.beard:
        m.blob('Beard', 0, -.10 * k, head - .135 * k, .17 * k, .135 * k, .095 * k, c)


def _hat(m, o, head, k):
    if o.hat is None:
        return
    c, top = o.hatc, head + .15 * k
    if o.hat == 'cap':
        m.blob('Hat', 0, .01 * k, top, .255 * k, .245 * k, .15 * k, c, 2)
        m.box('HatBrim', 0, -.25 * k, top - .035 * k, .27 * k, .17 * k, .03 * k, c, soft=.01)
    elif o.hat == 'sun':
        top += .02 * k
        m.post('HatBrim', 0, 0, top - .03 * k, .36 * k, .035 * k, c, sides=12)
        m.post('Hat', 0, .02 * k, top, .255 * k, .15 * k, c, top=.85)
        m.post('HatBand', 0, .02 * k, top, .262 * k, .05 * k, 'coral')
    elif o.hat == 'chef':
        m.post('HatBand', 0, .02 * k, top - .01 * k, .262 * k, .13 * k, c)
        m.blob('Hat', 0, .01 * k, top + .20 * k, .30 * k, .29 * k, .15 * k, c, 2)
    elif o.hat == 'pillbox':
        m.post('Hat', 0, .02 * k, top + .03 * k, .21 * k, .13 * k, c)
        m.post('HatBand', 0, .02 * k, top + .045 * k, .217 * k, .035 * k, 'gold')
    elif o.hat == 'helmet':
        m.blob('Hat', 0, .01 * k, top - .01 * k, .27 * k, .26 * k, .17 * k, c, 2)
        m.box('HatRidge', 0, .01 * k, top + .06 * k, .07 * k, .34 * k, .12 * k, c, top=(1, .5))
        m.post('HatBrim', 0, -.02 * k, top - .045 * k, .29 * k, .035 * k, c, sides=10)
    elif o.hat == 'peaked':
        m.post('Hat', 0, .015 * k, top - .01 * k, .258 * k, .14 * k, c, top=1.12)
        m.box('HatBrim', 0, -.265 * k, top - .02 * k, .26 * k, .13 * k, .03 * k, 'black', soft=.01)
        m.box('HatBadge', 0, -.262 * k, top + .03 * k, .06 * k, .03, .06 * k, 'gold')
    elif o.hat == 'band':
        m.post('HatBand', 0, 0, top - .06 * k, .262 * k, .055 * k, c, sides=10)


def _outfit(m, o, s, g):
    front = -.205 * s * g
    for item in o.wear:
        if item == 'tie':
            m.blob('ShirtFront', 0, -.042 * s, .80 * s, .095 * s, .185 * s * g, .15 * s, 'white')
            m.box('Tie', 0, front - .022 * s, .62 * s, .062 * s, .04, .25 * s, o.a, top=.62, rot=(-9, 0, 0))
        elif item == 'bow':
            m.blob('ShirtFront', 0, -.042 * s, .78 * s, .095 * s, .185 * s * g, .17 * s, 'white')
            for sx in (-1, 1):
                m.box(f'BowTie_{"R" if sx < 0 else "L"}', sx * .035 * s, front + .015, .885 * s, .075 * s, .05, .07 * s, o.a)
        elif item == 'apron':
            m.blob('Apron', 0, -.05 * s, .60 * s, .20 * s, .212 * s * g, .22 * s, o.a, 2, square=.85)
            m.box('ApronSkirt', 0, front - .005, .30 * s, .30 * s, .05, .26 * s, o.a, top=.92, rot=(6, 0, 0))
        elif item == 'skirt':
            m.post('Skirt', 0, 0, .29 * s, .29 * s * g, .25 * s, o.skirt or o.legs, top=.80, sides=10)
        elif item == 'badge':
            m.box('NameBadge', .115 * s, front + .025, .80 * s, .075 * s, .035, .045 * s, 'gold', soft=.004)
        elif item == 'scarf':
            m.blob('Scarf', 0, -.02 * s, .965 * s, .165 * s, .16 * s, .055 * s, o.a)
        elif item == 'belt':
            m.post('Belt', 0, 0, .485 * s, .262 * s * g, .055 * s, 'dark', sides=10)
        elif item == 'stripe':
            m.post('Stripe', 0, 0, .60 * s, .272 * s * g, .07 * s, o.a, sides=12)
        elif item == 'collar':
            m.blob('Collar', 0, -.01 * s, .955 * s, .15 * s, .145 * s, .045 * s, o.a)
        elif item == 'flower':
            m.blob('Flower', .11 * s, front + .02, .86 * s, .04 * s, .03 * s, .04 * s, 'coral', 0)
        else:
            raise KeyError(item)


def _bag(name, color, x=.47, w=.11, d=.30, h=.24, z=.24):
    def build(m, s, g, o):
        m.box(name, x * s * g, -.05 * s, z * s, w, d * s, h * s, color)
        m.box(name + 'Handle', x * s * g, -.05 * s, (z + h) * s, .03, .11 * s, .05 * s, 'dark')
    return build


def _pack(name, color):
    def build(m, s, g, o):
        m.box(name, 0, .27 * s * g, .52 * s, .33 * s, .19 * s, .40 * s, color, top=.86)
        m.box(name + 'Pocket', 0, .385 * s * g, .55 * s, .22 * s, .06 * s, .17 * s, 'mustard')
    return build


def _camera(m, s, g, o):
    m.box('Accessory_Camera', 0, -.24 * s * g, .66 * s, .15 * s, .08, .10 * s, 'charcoal')
    m.post('Accessory_CameraLens', 0, -.24 * s * g - .055, .71 * s, .035 * s, .05, 'steel', axis='y')


def _radio(m, s, g, o):
    m.box('Accessory_Radio', -.17 * s, -.19 * s * g, .74 * s, .06 * s, .05, .11 * s, 'black')


def _pouch(m, s, g, o):
    m.box('Accessory_ToolPouch', .20 * s * g, -.10 * s, .40 * s, .13 * s, .13 * s, .14 * s, 'walnut')
    m.box('Accessory_Wrench', .20 * s * g, -.10 * s, .52 * s, .03, .03, .11 * s, 'steel')


def _flat(name, color, w=.20, h=.14):
    def build(m, s, g, o):
        m.box(name, .33 * s * g, -.17 * s, .57 * s, w * s, .035, h * s, color, rot=(-25, 0, 0))
    return build


def _tray(m, s, g, o):
    m.post('Accessory_Tray', .40 * s * g, -.16 * s, .62 * s, .16 * s, .025, 'steel')
    m.post('Accessory_Glass', .40 * s * g, -.16 * s, .645 * s, .04 * s, .10 * s, 'coral', top=1.2)


def _cane(m, s, g, o):
    m.post('Accessory_Cane', .43 * s * g, -.10 * s, 0, .02, .58 * s, 'walnut')


def _towel(m, s, g, o):
    m.box('Accessory_Towel', .33 * s * g, -.13 * s, .60 * s, .20 * s, .20 * s, .10 * s, 'white')


CARRY = {
    'briefcase': _bag('Accessory_Briefcase', 'walnut'), 'tote': _bag('Accessory_FamilyTote', 'mustard'),
    'bag': _bag('Accessory_Bag', 'coral'), 'gold': _bag('Accessory_Handbag', 'gold', d=.22, h=.17),
    'case': _bag('Accessory_Case', 'navy', x=.50, w=.17, d=.32, h=.46, z=0.02),
    'childpack': _pack('Accessory_ChildBackpack', 'red'), 'pack': _pack('Accessory_Backpack', 'green'),
    'camera': _camera, 'radio': _radio, 'pouch': _pouch, 'phone': _flat('Accessory_Phone', 'black', .08, .13),
    'laptop': _flat('Accessory_Laptop', 'steel', .26, .17), 'clipboard': _flat('Accessory_Clipboard', 'oak'),
    'tray': _tray, 'cane': _cane, 'towel': _towel,
}
