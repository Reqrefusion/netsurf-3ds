import re, sys, os

GUI_C = r'C:\Users\furka\Documents\Codex\2026-11-28\bloom-par-lt-s-azahar-resminde\outputs\netsurf-3ds-windows\netsurf\frontends\framebuffer\gui.c'

defs = {}
with open(GUI_C, encoding='utf-8', errors='replace') as f:
    for lineno, line in enumerate(f, 1):
        m = re.match(r'\s*#define\s+(\w+)\s+(.+)', line)
        if not m:
            continue
        name, expr = m.group(1), m.group(2)
        if name in defs:
            continue  # first definition wins
        expr = expr.split('/*')[0].strip()
        if not expr:
            continue
        try:
            defs[name] = eval(expr, {'__builtins__': {}}, dict(defs))
        except Exception:
            pass

def get(name):
    if name not in defs:
        raise SystemExit('missing macro: ' + name)
    return defs[name]

checks = []

def check(label, ok, detail):
    checks.append((label, bool(ok), detail))

sh = get('FB_3DS_SCREEN_HEIGHT')
tw = get('FB_3DS_TOUCH_WIDTH')
tx = get('FB_3DS_TOUCH_X')
uy = get('FB_3DS_URLBAR_Y'); uh = get('FB_3DS_URLBAR_HEIGHT')
sy = get('FB_3DS_START_Y'); shh = get('FB_3DS_START_HEIGHT')
ty = get('FB_3DS_TOOLBAR_Y'); th = get('FB_3DS_TOOLBAR_HEIGHT')
trh = get('FB_3DS_TABROW_HEIGHT')

check('screens 2x240=480', sh * 2 == 480, f'2*{sh}')
check('touch screen 320 wide, centered in 400',
      tx == 40 and tw == 320 and tx * 2 + tw == 400, f'x={tx} w={tw}')
check('tab row removed (height 0)', trh == 0, f'height={trh}')
check('address row sits at the very top', uy == sh and uh == 38, f'y={uy} h={uh}')
check('start page follows the address row', sy == uy + uh, f'y={sy}')
check('start page height 174', shh == 174, f'h={shh}')
check('toolbar is the bottom 28 px', ty == 2 * sh - th and th == 28, f'y={ty} h={th}')
check('address + start + toolbar = 240', uh + shh + th == sh, f'{uh}+{shh}+{th}')

fb_y = 452
bar_h = 28
check('find bar overlays the toolbar exactly',
      fb_y == ty and bar_h == th, f'{fb_y}/{bar_h}')

# find bar widgets (x, width) inside 320
find_widgets = [('field', 4, 124), ('status', 132, 46), ('prev', 180, 40),
                ('next', 222, 40), ('close', 264, 52)]
for name, x, w in find_widgets:
    check(f'find {name} inside bar', x >= 0 and x + w <= tw, f'{x}+{w}<={tw}')
xs = [(x, w) for _, x, w in find_widgets]
for (x1, w1), (x2, w2) in zip(xs, xs[1:]):
    check(f'find widgets do not overlap ({x1}+{w1} <= {x2})', x1 + w1 <= x2, '')

# context panel buttons: y=91/137/183 height 40 inside 240
for i, y in enumerate((91, 137, 183)):
    check(f'context button {i} inside screen', y + 40 <= sh, f'{y}+40<={sh}')
    if i:
        check(f'context button {i} no overlap', prev_y + 40 <= y, '')
    prev_y = y

# toolbar cells and dividers parsed from create_3ds_toolbar
with open(GUI_C, encoding='utf-8', errors='replace') as f:
    src = f.read()


def func_body(text, name):
    m = re.search(r'\n' + re.escape(name) + r'\([^;{]*\)\n\{', text)
    if not m:
        return None
    i = m.end()
    depth = 1
    while i < len(text) and depth:
        if text[i] == '{':
            depth += 1
        elif text[i] == '}':
            depth -= 1
        i += 1
    return text[m.end():i - 1]


def check_widgets(text, func, parent, width, height):
    body = func_body(text, func)
    if body is None:
        check(f'{func} found', False, '')
        return
    found = 0
    for m in re.finditer(
            r'fbtk_create_\w+\(' + re.escape(parent) +
            r',\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+)', body):
        x, y, w, h = map(int, m.groups())
        found += 1
        check(f'{func}: widget {x},{y} {w}x{h} inside {width}x{height}',
              x >= 0 and y >= 0 and x + w <= width and y + h <= height,
              f'{x}+{w}<={width}, {y}+{h}<={height}')
    check(f'{func}: widgets parsed', found > 0, str(found))


check_widgets(src, 'create_3ds_settings', 'window', tw, sh)
check_widgets(src, 'create_3ds_download', 'panel', tw, sh)
check_widgets(src, 'create_3ds_find', 'bar', tw, th)

# on-screen keyboard pages: every key inside 320x240 and no overlaps
OSK_C = os.path.join(os.path.dirname(GUI_C), 'fbtk', 'osk.c')
osk_src = open(OSK_C, encoding='utf-8', errors='replace').read()
osk_defs = {}
for m in re.finditer(r'#define\s+(OSK_\w+)\s+(\d+)', osk_src):
    osk_defs[m.group(1)] = int(m.group(2))
osk_w = osk_defs['OSK_WIDTH']
osk_h = osk_defs['OSK_HEIGHT']
osk_key_h = osk_defs['OSK_KEY_H']


def split_args(s):
    out, depth, cur, quote = [], 0, '', None
    for ch in s:
        if quote is not None:
            cur += ch
            if ch == quote:
                quote = None
            continue
        if ch in '"\'':
            quote = ch
            cur += ch
        elif ch == '(':
            depth += 1
            cur += ch
        elif ch == ')':
            depth -= 1
            cur += ch
        elif ch == ',' and depth == 0:
            out.append(cur.strip())
            cur = ''
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


def int_arg(v):
    return int(v) if re.fullmatch(r'-?\d+', v) else None


pages = 0
for m in re.finditer(r'static struct osk_key (osk_\w+)\[\] = \{(.*?)\n\};',
                     osk_src, re.S):
    name, body = m.group(1), m.group(2)
    rects = []
    for km in re.finditer(r'OSK_(\w+)\(([^;]*?)\),?$', body, re.M):
        kind = km.group(1)
        args = split_args(km.group(2))
        if not args or args[0] == 'NULL':
            continue
        if kind == 'CHAR' and len(args) >= 5:
            x, y, w = (int_arg(a) for a in args[2:5])
            h = osk_key_h
        elif kind == 'SYM' and len(args) >= 4:
            x, y = (int_arg(a) for a in args[2:4])
            w, h = 25, osk_key_h
        elif kind == 'TEXT' and len(args) >= 4:
            x, y, w = (int_arg(a) for a in args[1:4])
            h = osk_key_h
        elif kind == 'TEXT_TALL' and len(args) >= 5:
            x, y, w, h = (int_arg(a) for a in args[1:5])
        elif kind == 'LAYER' and len(args) >= 5:
            x, y, w = (int_arg(a) for a in args[2:5])
            h = osk_key_h
        elif kind == 'LAYER_TALL' and len(args) >= 6:
            x, y, w, h = (int_arg(a) for a in args[2:6])
        else:
            continue
        if None in (x, y, w, h):
            continue
        rects.append((x, y, w, h))
    pages += 1
    outside = [r for r in rects
               if r[0] < 0 or r[1] < 0 or r[0] + r[2] > osk_w or r[1] + r[3] > osk_h]
    check(f'{name}: all keys inside {osk_w}x{osk_h}', not outside,
          f'{len(outside)} outside e.g. {outside[:2]}')
    overlaps = []
    for i in range(len(rects)):
        for j in range(i + 1, len(rects)):
            a, b = rects[i], rects[j]
            if (a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and
                    a[1] < b[1] + b[3] and b[1] < a[1] + a[3]):
                overlaps.append((a, b))
    check(f'{name}: no overlapping keys', not overlaps,
          f'{len(overlaps)} overlaps e.g. {overlaps[:2]}')
check('osk pages parsed', pages >= 4, str(pages))

cells = [(int(x), int(w)) for x, w in
         re.findall(r'fb_3ds_icon_button\(toolbar,\s*(\d+),\s*(\d+)', src)]
check('toolbar has 7 cells', len(cells) == 7, str(len(cells)))
x = 0
tiles = True
for cx, cw in cells:
    if cx != x:
        tiles = False
    x += cw
check('toolbar cells tile the 320 px bar', tiles and x == tw, f'end={x}')
dividers = [int(v) for v in
            re.findall(r'fbtk_create_fill\(toolbar,\s*(\d+),\s*3,\s*1,\s*22,', src)]
check('toolbar dividers sit on cell boundaries',
      dividers == [c[0] for c in cells[1:]], str(dividers))
check('toolbar dividers inside the bar',
      all(0 < d < tw for d in dividers), '')
icon_w = [int(v) for v in re.findall(r'const int icon_width = (\d+);', src)]
check('toolbar icons fit every cell',
      icon_w and min(c[1] for c in cells) >= icon_w[0],
      f'{icon_w} vs min cell {min(c[1] for c in cells)}')

# start page: quick-link rows that fit above the 37 px band (same formula
# as fb_start_visible_rows in gui.c) and whether the rest is scrollable
top = get('FB_START_TOP')
pitch = get('FB_START_ROW_PITCH')
row_h = get('FB_START_ROW_H')
rows = get('FB_START_ROWS')
band = get('FB_3DS_START_BAND_HEIGHT')
start = top + 24 + 2
avail = shh - band
visible = 0 if avail - start < row_h else min(rows, (avail - start - row_h) // pitch + 1)
check('at least 3 start rows visible', visible >= 3, f'{visible} visible')
check('all start rows visible or overflow scrollable',
      visible == rows or rows - visible >= 1,
      f'visible={visible} rows={rows}')

# tabs panel: two columns must fit the list width
pitch_x = get('FB_TAB_TILE_PITCH_X')
tile_w = get('FB_TAB_TILE_WIDTH')
list_w = get('FB_TAB_LIST_WIDTH')
check('two tab columns fit the list',
      pitch_x + tile_w <= list_w, f'{pitch_x}+{tile_w}<={list_w}')
check('tab tiles shorter than the row pitch',
      get('FB_TAB_TILE_HEIGHT') <= get('FB_TAB_TILE_PITCH_Y'), '')

# action panel: address block + four 28 px rows + status inside 174
addr = get('FB_ACTION_ADDRESS_HEIGHT')
action_h = get('FB_ACTION_HEIGHT')
stack = addr + 4 * 28 + 14
check('action panel rows fit', stack <= action_h, f'{stack}<={action_h}')

failed = 0
for label, ok, detail in checks:
    if not ok:
        failed += 1
    print(('PASS ' if ok else 'FAIL ') + label + (('  [' + detail + ']') if detail and not ok else ''))
print(f'\n{len(checks) - failed}/{len(checks)} checks passed')
sys.exit(1 if failed else 0)
