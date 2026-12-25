"""Puts the guide's pages together: python3 tools/build_docs.py
Each page's text is in docs/_src/<page>.html: first its title, then one sentence about it, then the text.
This adds the list of pages, the bar on top and "next page", and writes docs/<page>.html, which GitHub Pages
serves as they are (Settings > Pages > Deploy from a branch > main, /docs). It also reports missing pictures and links."""
import html, os, re, sys

ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'docs')
if len(sys.argv) > 1:
    ROOT = sys.argv[1]
REPO = 'https://github.com/DevianceLe/Zelda-Classic-Vulkan'
RELEASE = 'X.17.1'   # the newest published version: change it at each release. @RELEASE@ in a page's text becomes this
NAV = [
    ('Start here', [('index', 'Welcome'), ('download', 'Download and start')]),
    ('Play', [('first-game', 'Your first game'), ('controls', 'Keys and gamepads'), ('more-quests', 'Play more quests'),
              ('saving', 'Saving, replays, cheats'), ('settings', 'Settings worth knowing'), ('problems', 'Something is wrong')]),
    ('Make your own', [('zquest', 'A tour of ZQuest'), ('lesson-1', '1. Change a screen'), ('lesson-2', '2. Your own map'),
                       ('lesson-3', '3. A cave with a sword'), ('lesson-4', '4. Into a dungeon'), ('lesson-5', '5. Your own dungeon'), ('what-next', 'What next')]),
    ('ZQuest in depth', [('tiles-combos', 'Tiles and combos'), ('colors', 'Colors'), ('screens', 'Screens and layers'),
                         ('secrets', 'Secrets and puzzles'), ('warps', 'Warps and DMaps'), ('items', 'Items and shops'),
                         ('enemies', 'Enemies and bosses'), ('texts', 'Texts and people'), ('subscreens', 'Top bar and inventory'),
                         ('sound', 'Music and sound'), ('quest-setup', 'Rules and quest setup'), ('scripts', 'Your first script'),
                         ('newer-quests', 'Quests for 2.55 and 3.0')]),
    ('Look it up', [('words', 'Words explained'), ('zquest-keys', 'ZQuest keys and menus'), ('zquest-help', 'ZQuest trouble, backups')]),
]
ORDER = [p for _, ps in NAV for p in ps]
bad = 0


def side(cur):
    out = []
    for head, pages in NAV:
        out.append('<h2>%s</h2>\n<ul>' % head)
        for name, label in pages:
            out.append('<li><a href="%s.html"%s>%s</a></li>' % (name, ' aria-current="page"' if name == cur else '', label))
        out.append('</ul>')
    return '\n'.join(out)


for k, (name, label) in enumerate(ORDER):
    src = os.path.join(ROOT, '_src', name + '.html')
    if not os.path.exists(src):
        print('missing page: %s' % name); bad += 1; continue
    title, about, body = open(src, encoding='utf-8').read().replace('@RELEASE@', RELEASE).split('\n', 2)
    nxt = ''
    if k:
        nxt += '<a href="%s.html"><span>Back</span>%s</a>' % ORDER[k - 1]
    if k + 1 < len(ORDER):
        nxt += '<a class="fwd" href="%s.html"><span>Next</span>%s</a>' % ORDER[k + 1]
    head = title if name == 'index' else title + ' - Zelda Classic Vulkan guide'
    page = f'''<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{html.escape(head)}</title>
<meta name="description" content="{html.escape(about)}">
<link rel="icon" href="assets/heart.svg" type="image/svg+xml">
<link rel="stylesheet" href="assets/style.css">
</head>
<body>
<a class="skip" href="#text">Skip to the text</a>
<header class="top"><div>
<a class="name" href="index.html">Zelda Classic Vulkan guide</a>
<nav class="links" aria-label="Project"><a href="{REPO}/releases/latest">Download</a><a href="{REPO}">GitHub</a></nav>
<button id="pages" type="button" aria-expanded="false" aria-controls="side">All pages</button>
</div></header>
<div class="wrap">
<nav class="side" id="side" aria-label="Pages"><div>
{side(name)}
</div></nav>
<main id="text">
{body.strip()}
<nav class="next" aria-label="Next page">{nxt}</nav>
</main>
</div>
<footer><div>
<p>Written for version {RELEASE}. Something here wrong or unclear? <a href="{REPO}/issues">Tell us on GitHub</a>.</p>
<p>Zelda Classic is a fan project, not affiliated with or endorsed by Nintendo.</p>
</div></footer>
<script src="assets/site.js"></script>
</body>
</html>
'''
    open(os.path.join(ROOT, name + '.html'), 'w', encoding='utf-8', newline='\n').write(page)
    ids = set(re.findall(r'\bid="([^"]+)"', page))
    for ref in re.findall(r'(?:src|href)="([^"]+)"', page):
        if re.match(r'(https?:|mailto:)', ref):
            continue
        path, _, frag = ref.partition('#')
        if path and not os.path.exists(os.path.join(ROOT, path)) and path[:-5] not in dict(ORDER):
            print('%s: no such file: %s' % (name, ref)); bad += 1
        if frag:
            other = os.path.join(ROOT, '_src', path[:-5] + '.html') if path else src
            there = open(other, encoding='utf-8').read() if os.path.exists(other) else ''
            if 'id="%s"' % frag not in there and frag not in ids:
                print('%s: no such place: %s' % (name, ref)); bad += 1
    for tag in re.findall(r'<img\b[^>]*>', page):
        if 'alt="' not in tag or 'width="' not in tag:
            print('%s: a picture without alt or size: %s' % (name, tag[:90])); bad += 1
print('%d pages, %d problems' % (len(ORDER), bad))
sys.exit(1 if bad else 0)
