"""Generate copy and insert operations for the GOAL modules in the Forge release."""
from pathlib import Path
from hashlib import sha256
import argparse
import struct

GROUPS = {
    'GAME.CGO': 'background game-info level target-util projectile target-handler target '
                'gun-blue-shot gun-yellow-shot gun-red-shot gun-dark-shot drawable main '
                'hud-classes enemy guard-projectile',
    'CWI.DGO': 'vehicle hvehicle guard-rifle guard-states',
    'WWD.DGO': 'wlander-male',
}

def instructions(old, new):
    # Index aligned windows. A moved instruction block only needs an offset.
    width = 12
    index = {old[i:i+width]: i for i in range(0, len(old)-width+1, 4)}
    start = i = 0
    while i + width <= len(new):
        pos = index.get(new[i:i+width])
        if pos is None:
            i += 1
            continue
        n = width
        while i+n < len(new) and pos+n < len(old) and old[pos+n] == new[i+n]:
            n += 1
        while start < i and pos and new[i-1] == old[pos-1]:
            i -= 1
            pos -= 1
            n += 1
        if i > start:
            yield struct.pack('<ii', -1, i-start) + new[start:i]
        yield struct.pack('<ii', pos, n)
        i += n
        start = i
    if start < len(new):
        yield struct.pack('<ii', -1, len(new)-start) + new[start:]

def generate(clean, mod):
    result = bytearray(b'JKP1')
    for archive, keys in GROUPS.items():
        names = keys.split()
        result += bytes([len(names)])
        for key in names:
            old, new = [(d/(key+'.o')).read_bytes() for d in (clean,mod)]
            if not old or not new or old == new:
                raise ValueError('Check both builds of ' + key)
            ops = list(instructions(old, new))
            result += bytes([len(key)]) + key.encode('ascii')
            result += sha256(old).digest() + sha256(new).digest()
            result += struct.pack('<ii', len(new), len(ops)) + b''.join(ops)
            print(archive, key, len(old), len(new), len(ops))
    return result

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('clean', type=Path, help='original out/jak3/obj directory')
    parser.add_argument('patched', type=Path, help='patched out/jak3/obj directory')
    parser.add_argument('destination', type=Path, help='path to the output jak3.jkp file')
    args = parser.parse_args()
    args.destination.write_bytes(generate(args.clean, args.patched))
