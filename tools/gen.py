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
BIG = 400                      # drawn at this size, then reduced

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


def glyphs(text):
    """The line drawn large, cropped to its ink."""
    f = font(BIG)
    box = f.getbbox(text)
    im = Image.new('L', (box[2] - box[0] + 8, box[3] - box[1] + 8), 0)
    ImageDraw.Draw(im).text((4 - box[0], 4 - box[1]), text, font=f, fill=255)
    return im.crop(im.getbbox())


def stretch(line, height):
    """The line from edge to edge and to its height: the letters are stretched,
    not spaced out. Reduced, made black and white, then cropped and stretched
    once more, so its ink touches all four sides."""
    small = line.resize((WIDE, height), Image.BOX).point(lambda v: 255 if v > 120 else 0)
    return small.crop(small.getbbox()).resize((WIDE, height), Image.NEAREST)


def phrase(step, hour):
    return picture([t.format(HOURS[hour]) for t in STEPS[step]])


# The little words between the ones that tell the time get less height, so
# the quarter and the hour stand out.
MINOR = {'over': 0.5, 'voor': 0.5, 'uur': 0.6, 'minuten': 0.6, 'minuut': 0.6}


def picture(lines):
    """The phrase filling the whole box: every line as wide as the box, and all
    lines together as high, GAP apart. A line's share of the height is the
    height it has when stretched to the width, the little words in MINOR
    scaled down; whole rows, shared out by largest remainder."""
    drawn = [glyphs(t) for t in lines]
    want = [WIDE * d.height / d.width * MINOR.get(t, 1) for t, d in zip(lines, drawn)]
    room = HIGH - GAP * (len(lines) - 1)
    exact = [w * room / sum(want) for w in want]
    heights = [int(e) for e in exact]
    for i in sorted(range(len(lines)), key=lambda i: exact[i] - heights[i],
                    reverse=True)[:room - sum(heights)]:
        heights[i] += 1
    im = Image.new('L', (WIDE, HIGH), 0)
    y = 0
    for d, h in zip(drawn, heights):
        im.paste(stretch(d, h), (0, y))
        y += h + GAP
    return im.convert('1')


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
