"""Turns catalog.txt into models."""
from __future__ import annotations

import re
from pathlib import Path

from . import fixtures, furnishings, oneoffs, people, structures
from .kit import Model

LINE = re.compile(r'^A(\d{3,})\s+([\d.]+)x([\d.]+)x([\d.]+)\s+(\S.*?)\s*(?:#\s*(.*))?$')
RENAMED = {'bin': 'bin_'}


class Options(dict):
    """Catalog options as attributes; anything not given is None."""

    def __getattr__(self, name):
        return self.get(name)

    def at(self, x, y, z):
        """Options for a small model placed on top of another."""
        return Options(x=x, y=y, z=z)


PERSON = dict(skin='skin1', hair='hair1', girth=1.0, wear=(), carry=(), cut='short', legs='navy', shoes='dark', c='teal')


def _value(text: str):
    try:
        return float(text) if '.' in text else int(text)
    except ValueError:
        return text


def _builder(name: str):
    for module in (furnishings, structures, fixtures, oneoffs, people):
        found = getattr(module, RENAMED.get(name, name), None)
        if callable(found) and found.__module__ == module.__name__:
            return found
    raise KeyError(f'no builder called {name}')


def parse(line: str):
    match = LINE.match(line)
    if not match:
        raise ValueError(f'cannot read catalog line: {line}')
    number, w, d, h, spec, title = match.groups()
    name, *words = spec.split()
    options = Options(PERSON) if name == 'person' else Options()
    for word in words:
        key, given, value = word.partition('=')
        options[key] = _value(value) if given else True
    if name == 'person':
        for key in ('wear', 'carry'):
            if isinstance(options[key], str):
                options[key] = options[key].split('+')
    return f'HH_A{number}', name, (float(w), float(d), float(h)), options, title


def load(path: Path | None = None) -> dict:
    path = path or Path(__file__).with_name('catalog.txt')
    out = {}
    for line in path.read_text(encoding='utf-8').splitlines():
        if line.strip() and not line.startswith('#'):
            asset_id, *rest = parse(line)
            if asset_id in out:
                raise ValueError(f'{asset_id} is listed twice')
            out[asset_id] = tuple(rest)
    return out


def build(entry) -> Model:
    name, size, options, title = entry
    model = Model()
    try:
        _builder(name)(model, *size, options)
    except Exception as error:
        raise RuntimeError(f'{title}: {error}') from error
    return model.finish()
