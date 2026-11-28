"""Prove rotated boxed coordinate layouts from complete AABB partitions."""
import itertools
import math
import struct
from bisect import bisect_left,bisect_right


def decode(bits, rotation):
    rotation &= 63
    bits = ((bits >> rotation) | (bits << ((64 - rotation) & 63))) & ((1 << 64) - 1)
    return struct.unpack('<d', struct.pack('<Q', bits))[0]


def candidates(numbers):
    integers = [(i, row) for i, row in enumerate(numbers) if row['type'].endswith('Integer')]
    inputs = [(1 << i, row['value'], (row['field']['offset'], 0, 0, 64)) for i, row in enumerate(numbers) if row['type'].endswith('Long')]
    for (i, a), (j, b) in itertools.combinations(integers, 2):
        if a['field']['offset'] > b['field']['offset']:
            a, b = b, a
        inputs.append(((1 << i) | (1 << j), a['value'] | (b['value'] << 32), (a['field']['offset'], b['field']['offset'], 0, 32)))
    rows = []
    for mask, bits, codec in inputs:
        for rotation in range(64):
            value = decode(bits, rotation)
            if math.isfinite(value) and abs(value) < 1e7 and (value == 0 or abs(value) > .001):
                rows.append((value, mask, (codec[0], codec[1], rotation, codec[3])))
    return rows


def bounds(numbers):
    if not 6 <= len(numbers) <= 12:
        return []
    values = sorted(candidates(numbers))
    widths = [struct.unpack('<f', struct.pack('<f', value))[0] for value in (.6, 1.8, 1.65, 1.5)]
    widths += [.6, 1.8, 1.65, 1.5]
    pairs = [[], []]
    numeric=[row[0] for row in values]
    for low in values:
        for kind,expected in ((0,set((widths[0],widths[4]))),(1,set(widths[1:4]+widths[5:]))):
            for width in expected:
                target=low[0]+width
                for high in values[bisect_left(numeric,target-1e-9):bisect_right(numeric,target+1e-9)]:
                    if not low[1]&high[1] and abs(high[0]-low[0]-width)<1e-9:pairs[kind].append((low,high))
    matches = []
    for vertical in pairs[1]:
        vm = vertical[0][1] | vertical[1][1]
        for first, second in itertools.combinations(pairs[0], 2):
            fm, sm = first[0][1] | first[1][1], second[0][1] | second[1][1]
            if vm & fm or vm & sm or fm & sm or vm | fm | sm != (1 << len(numbers)) - 1:
                continue
            if abs((first[1][0]-first[0][0])-(second[1][0]-second[0][0])) > 1e-9:
                continue
            # X/Z stay explicitly interchangeable until the renderer votes.
            horizontal = sorted((first, second), key=lambda pair: pair[0][2])
            ordered = [horizontal[0][0], vertical[0], horizontal[1][0], horizontal[0][1], vertical[1], horizontal[1][1]]
            matches.append(ordered)
    unique = {tuple(row[2] for row in match): match for match in matches}
    return list(unique.values())
