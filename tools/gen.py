"""Draws the fuzzy time per quarter, every phrase filling the panel's box.

The words of Arnouds Fuzzy Time (fuzzy-kwartier): Montserrat ExtraBold, each
line stretched from edge to edge. Run from the project root:
python3 tools/gen.py (needs Pillow and Montserrat).
"""
import glob
import json

from PIL import Image, ImageDraw, ImageFont

FONT = [p for p in glob.glob('/usr/share/fonts/truetype/google-fonts/ofl/montserrat/*.ttf')
        if 'Italic' not in p][0]
# The room for the words inside the ring on the Pebble 2 Duo (src/c/fuzzy.h).
WIDE, HIGH = 118, 118
STRIDE = (WIDE + 7) // 8       # bytes per row
GAP = 6
S = 4                          # drawn this much larger, then reduced

HOURS = ['twaalf', 'een', 'twee', 'drie', 'vier', 'vijf', 'zes', 'zeven', 'acht', 'negen',
         'tien', 'elf']
# The four quarters: on the hour, quarter past, half to the next, quarter to.
STEPS = [['{}', 'uur'], ['kwart', 'over', '{}'], ['half', '{}'], ['kwart', 'voor', '{}']]
# 13:30-13:37 counts down to 1337, as in randomfuzzy and grosso modo: from
# "nog zeven minuten tot 1337" to "nog één minuut", then "happy leet".
COUNT = ['', 'één', 'twee', 'drie', 'vier', 'vijf', 'zes', 'zeven']


def leet_lines(left):
    if left == 0:
        return ['happy', 'leet']
    return [f'nog {COUNT[left]}', 'minuten' if left > 1 else 'minuut', 'tot 1337']


def font(size):
    f = ImageFont.truetype(FONT, size)
    f.set_variation_by_name('ExtraBold')
    return f


def ink(text, size):
    return font(size).getbbox(text)


def widest(text):
    """The largest size at which the line fits the width."""
    size = 10
    while ink(text, size + 1)[2] - ink(text, size + 1)[0] <= WIDE and size < 90:
        size += 1
    return size


def sizes(lines):
    """Every line as wide as can be, but no taller than the block allows."""
    most = [widest(t) for t in lines]
    for cap in range(90, 8, -1):
        chosen = [min(cap, m) for m in most]
        tall = sum(ink(t, s)[3] - ink(t, s)[1] for t, s in zip(lines, chosen))
        if tall + GAP * (len(lines) - 1) <= HIGH:
            return chosen
    raise ValueError(lines)


def spread(im, text, f, width, height, y, box):
    """The line from edge to edge and to its height: the letters are stretched, not spaced out."""
    w, h = box[2] - box[0], box[3] - box[1]
    line = Image.new('L', (w, h), 0)
    ImageDraw.Draw(line).text((-box[0], -box[1]), text, font=f, fill=255)
    im.paste(255, (0, y),
             line.resize((width, height), Image.BOX).point(lambda v: 255 if v > 120 else 0))


def phrase(step, hour):
    return picture([t.format(HOURS[hour]) for t in STEPS[step]])


# The little words between the ones that tell the time get less height, so
# the quarter and the hour stand out.
MINOR = {'over': 0.5, 'voor': 0.5, 'uur': 0.6, 'minuten': 0.6, 'minuut': 0.6}


def picture(lines):
    """The phrase filling the whole box: each line as wide as the box, and all
    lines together as high, each in proportion to its own height, the little
    words in MINOR scaled down."""
    chosen = sizes(lines)
    boxes = [ink(t, s * S) for t, s in zip(lines, chosen)]
    room = HIGH * S - GAP * S * (len(lines) - 1)
    weight = [(b[3] - b[1]) * MINOR.get(t, 1) for t, b in zip(lines, boxes)]
    natural = sum(weight)
    im = Image.new('L', (WIDE * S, HIGH * S), 0)
    y = 0
    for i, (text, size, box) in enumerate(zip(lines, chosen, boxes)):
        top = round(y)
        bottom = HIGH * S if i == len(lines) - 1 else round(y + weight[i] * room / natural)
        spread(im, text, font(size * S), WIDE * S, bottom - top, top, box)
        y = bottom + GAP * S
    return im.resize((WIDE, HIGH), Image.BOX).point(lambda v: 255 if v > 120 else 0).convert('1')


def rows(image):
    """The picture as the watch keeps it: rows of STRIDE bytes, leftmost pixel lowest bit."""
    px = image.load()
    out = []
    for y in range(image.height):
        row = bytearray(STRIDE)
        for x in range(image.width):
            if px[x, y]:
                row[x // 8] |= 1 << (x % 8)
        out.append(bytes(row))
    return out


def pack_bytes(image):
    """Each row XOR the one above, then run lengths (src/c/fuzzy.c's fuzzy_unpack)."""
    previous, flat = bytes(STRIDE), bytearray()
    for row in rows(image):
        flat += bytes(a ^ b for a, b in zip(row, previous))
        previous = row
    out, i = bytearray(), 0

    def run_at(i):
        n = 1
        while i + n < len(flat) and n < 130 and flat[i + n] == flat[i]:
            n += 1
        return n

    while i < len(flat):
        n = run_at(i)
        if n >= 3:                      # 128..255: the next byte, 3..130 times
            out += bytes([128 + n - 3, flat[i]])
            i += n
        else:                           # 0..127: 1..128 bytes as they are
            j = i
            while j < len(flat) and j - i < 128 and run_at(j) < 3:
                j += 1
            out += bytes([j - i - 1]) + flat[i:j]
            i = j
    return bytes(out)


def pictures():
    for step in range(len(STEPS)):
        for hour in range(12):
            yield f'q{step}_{hour:02d}', f'WORDS_{step}_{hour:02d}', phrase(step, hour)
    for left in range(len(COUNT)):
        yield f'leet{left}', f'WORDS_LEET_{left}', picture(leet_lines(left))


def main():
    package = json.load(open('package.json'))
    media = [m for m in package['pebble']['resources']['media']
             if not m['name'].startswith('WORDS_')]
    names, total = [], 0
    for file, name, image in pictures():
        data = pack_bytes(image)
        open(f'resources/words/{file}.bin', 'wb').write(data)
        total += len(data)
        media.append({'type': 'raw', 'name': name, 'file': f'words/{file}.bin'})
        names.append(name)
    quarters = names[:len(STEPS) * 12]
    table = ['  {' + ', '.join('RESOURCE_ID_' + n for n in quarters[i:i + 12]) + '},'
             for i in range(0, len(quarters), 12)]
    leet = ', '.join('RESOURCE_ID_' + n for n in names[len(quarters):])
    open('src/c/phrases.h', 'w').write('\n'.join(
        ['// Generated by tools/gen.py: one picture per quarter and spoken hour, and',
         '// one per minute of the countdown to 1337.',
         '// clang-format off', '#pragma once', '#include <pebble.h>', '',
         f'#define WORDS_W {WIDE}', f'#define WORDS_H {HIGH}', f'#define WORDS_STRIDE {STRIDE}',
         '', '#if defined(TEST_ENV)', '// The host tests have no resources.',
         '#define WORDS_RESOURCE(step, hour) ((uint32_t)(1 + (step) * 12 + (hour)))',
         '#define LEET_RESOURCE(left) ((uint32_t)(100 + (left)))', '#else',
         f'static const uint32_t s_words_resources[{len(STEPS)}][12] = {{'] + table
        + ['};', f'static const uint32_t s_leet_resources[{len(COUNT)}] = {{{leet}}};',
           '#define WORDS_RESOURCE(step, hour) (s_words_resources[step][hour])',
           '#define LEET_RESOURCE(left) (s_leet_resources[left])', '#endif',
           '// clang-format on', '']))
    package['pebble']['resources']['media'] = media
    json.dump(package, open('package.json', 'w'), indent=2)
    open('package.json', 'a').write('\n')
    print(len(names), 'phrases,', total, 'bytes packed')


if __name__ == '__main__':
    main()
