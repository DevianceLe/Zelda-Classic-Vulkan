#!/usr/bin/env python3
"""Generates src/port/zqeditor/zq_hotkeys_data.h: the hotkeys of 2.55's and 3.0's ZQuest builds.

The commands (names, help texts, the groups of 3.0's hotkey list, and what each runs here) and the
keys each build gives them, from the build inventory (every build's own source, zquiinv) and 3.0's
zq_hotkey.cpp and render_hotkeys.cpp (the help texts and groups).

    python3 tools/zq_gen_hotkeys.py <zquiinv's out folder> <upstream 3.0 source tree>
"""
import importlib.util
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'src', 'port', 'zqeditor', 'zq_hotkeys_data.h')


def module(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(ROOT, 'tools', name + '.py'))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


g300 = module('zq_gen_ui_profiles_300')
g255 = module('zq_gen_ui_255')

# what runs a command that no menu entry does: zq_key_commands.h's actions, by command
COMMANDS = {
    'ZQKEY_MINUS_FLAG': '@flag_less', 'ZQKEY_PLUS_FLAG': '@flag_more',
    'ZQKEY_RESET_TRANSP': '@reset_transparency', 'ZQKEY_TOGGLE_DARK': '@toggle_dark',
    'ZQKEY_DRAWING_MODE': '@drawing_mode', 'ZQKEY_GOTO_PAGE': '@goto_page', 'ZQKEY_SHOW_CMB_CS_INFO': '@combo_info',
    'ZQKEY_MINUS_COLOR': '@cset_less', 'ZQKEY_PLUS_COLOR': '@cset_more',
    'ZQKEY_MINUS_SCR_PAL': '@palette_less', 'ZQKEY_PLUS_SCR_PAL': '@palette_more',
    'ZQKEY_MINUS_16_SCR_PAL': '@palette_less16', 'ZQKEY_PLUS_16_SCR_PAL': '@palette_more16',
    'ZQKEY_GRID_COLOR': '@grid_color', 'ZQKEY_COMBO_COL_MODE': '@space_bar',
    'ZQKEY_CHANGE_ALIAS_ORIGIN': '@alias_origin',
    'ZQKEY_SCROLL_SCREEN_UP': '@screen_up', 'ZQKEY_SCROLL_SCREEN_DOWN': '@screen_down',
    'ZQKEY_SCROLL_SCREEN_LEFT': '@screen_left', 'ZQKEY_SCROLL_SCREEN_RIGHT': '@screen_right',
    'ZQKEY_WARP_SCREEN_UP': '@warp_up', 'ZQKEY_WARP_SCREEN_DOWN': '@warp_down',
    'ZQKEY_WARP_SCREEN_LEFT': '@warp_left', 'ZQKEY_WARP_SCREEN_RIGHT': '@warp_right',
    'ZQKEY_SCROLL_COMBO_UP': '@combos_up', 'ZQKEY_SCROLL_COMBO_DOWN': '@combos_down',
    'ZQKEY_SCROLL_COMBO_LEFT': '@combos_left', 'ZQKEY_SCROLL_COMBO_RIGHT': '@combos_right',
    'ZQKEY_COMBO_PAGEUP': '@combos_page_up', 'ZQKEY_COMBO_PAGEDN': '@combos_page_down',
    'ZQKEY_SQUAREPANEL_UP': '@panel_up', 'ZQKEY_SQUAREPANEL_DOWN': '@panel_down',
    'ZQKEY_CAUTO_HEIGHTMINUS': '@autocombo_lower', 'ZQKEY_CAUTO_HEIGHTPLUS': '@autocombo_higher',
    'ZQKEY_BACK': '@go_back', 'ZQKEY_FORWARD': '@go_forward',
    'ZQKEY_RULESETS': '@rulesets', 'ZQKEY_RULETMPLS': '@rule_templates',
    'ZQKEY_SCREEN_TRIGGERS': '@combo_triggers',
    'ZQKEY_SHOW_HOTKEYS': '@list_hotkeys', 'ZQKEY_BIND_HOTKEYS': '@hotkeys',
    'ZQKEY_COMPILE_QUICK': '@compile_quick', 'ZQKEY_COMPILE_SMART': '@compile_smart',
    'ZQKEY_SCREEN_SCREENSHOT': '@screen_snapshot', 'ZQKEY_AMBIENT_MUSIC': '@zc_forever',
    'ZQKEY_ALIASES': 'Quest/Graphics/Combo Aliases', 'ZQKEY_CMBPOOLS': 'Quest/Graphics/Combo Pools...',
    'ZQKEY_AUTOCMB': 'Quest/Graphics/Autocombos...', 'ZQKEY_SCREEN_NOTES': '@screen_notes',
    'ZQKEY_SCREEN_ZOOM_IN': '@zoom_in', 'ZQKEY_SCREEN_ZOOM_OUT': '@zoom_out',
    'ZQKEY_TESTMODE': 'Quest/Test...', 'ZQKEY_VIEW_MAP': 'View/View Map...', 'ZQKEY_EXIT': 'File/Exit',
    'ZQKEY_EDIT_SCREEN_SCRIPT': 'Screen/2.55/3.0 Screen Data...',
}
for i in range(7):
    COMMANDS['ZQKEY_LYR_%d' % i] = '@layer%d' % i
for i in range(16):
    COMMANDS['ZQKEY_SCR_LPAL_%d' % i] = '@level_palette%d' % i

# what hotkeys run that no menu entry does, by procedure
PROCS = {'onZoomIn': '@zoom_in', 'onZoomOut': '@zoom_out', 'call_testqst_dialog': 'Quest/Test...',
         'onShowDarkness': '@q30_darkness', 'onViewMapEx': 'View/View Map...', 'onCmdExit': 'File/Exit',
         'onScreenScript': ('Screen/2.55/3.0 Screen Data...', 0x255)}

NEEDS = {
    '@compile_quick': 0x255, '@compile_smart': 0x255, '@rulesets': 0x255, '@rule_templates': 0x255,
    '@screen_notes': 0x255, 'Quest/Graphics/Combo Pools...': 0x255, 'Quest/Graphics/Autocombos...': 0x255,
    'Screen/2.55/3.0 Screen Data...': 0x255,
}

# the commands with a default key in every build, set in loops the inventory doesn't read
LOOPS = {}
for i in range(7):
    LOOPS['ZQKEY_LYR_%d' % i] = ['%d' % i, 'Num%d' % i]
for i in range(16):
    LOOPS['ZQKEY_SCR_LPAL_%d' % i] = (['Ctrl+%d' % i, 'Ctrl+Num%d' % i] if i < 10 else
                                      ['Ctrl+Shift+%d' % (i - 10), 'Ctrl+Shift+Num%d' % (i - 10)])

NAMES = {
    'DEL': 'Del', 'DEL_PAD': 'DelPad', 'ENTER_PAD': 'EnterPad', 'MINUS_PAD': 'MinusPad', 'PLUS_PAD': 'PlusPad',
    'SLASH_PAD': 'SlashPad', 'ASTERISK': 'Asterisk', 'PGUP': 'PgUp', 'PGDN': 'PgDn', 'UP': 'Up', 'DOWN': 'Down',
    'LEFT': 'Left', 'RIGHT': 'Right', 'SPACE': 'Space', 'ENTER': 'Enter', 'HOTKEY_MOUSE_BACK': 'MouseBack',
    'HOTKEY_MOUSE_FORWARD': 'MouseForward', 'HOTKEY_MOUSE_MIDDLE': 'MiddleClick', '-': 'Minus', '=': 'Equals',
    ',': 'Comma', '.': 'Period', '/': 'Slash', '~': 'Tilde', '[': 'OpenBrace', ']': 'CloseBrace',
}


def key_name(k):
    parts = k.split('+')
    base = parts[-1]
    if base.upper() in NAMES:
        base = NAMES[base.upper()]
    elif not (re.match(r'^[A-Z0-9]$', base) or re.match(r'^F([1-9]|1[0-2])$', base) or re.match(r'^Num\d$', base)):
        raise SystemExit('zq_gen_hotkeys: no name for the key %s' % k)
    return '+'.join(parts[:-1] + [base])


def cstr(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def help_texts(up):
    s = open(os.path.join(up, 'src', 'zq', 'zq_hotkey.cpp'), encoding='latin-1').read()
    i = s.index('char const* get_hotkey_helptext(uint hkey)')
    body = s[i:s.index('\n}\n', i)]
    out, cur = {}, []
    for case, text, _ in re.findall(r'case (ZQKEY_\w+):|return\s*((?:"(?:[^"\\]|\\.)*"\s*)+);|(break;)', body):
        if case:
            cur.append(case)
            continue
        if text:
            t = ''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', text))
            for k in cur:
                out[k] = t
        cur = []
    return out


def groups(up):
    s = open(os.path.join(up, 'src', 'zq', 'render_hotkeys.cpp'), encoding='latin-1').read()
    lists = {m.group(1): re.findall(r'ZQKEY_\w+', m.group(2))
             for m in re.finditer(r'const std::vector<int> (\w+) = \{(.*?)\};', s, re.S)}
    return [(n, lists.get(l, [])) for n, l in re.findall(r'\{"([^"]+)", (\w+|\{\})\}', s)]


def build_number(b):
    """(generation, number) of a build with hotkeys, or None."""
    m = re.match(r'^2\.55\.(\d+)$', b)
    if m:
        return 0x255, int(m.group(1))
    n = g300.prerelease(b)
    return None if n is None else (0x300, n)


def main():
    inv = sys.argv[1] if len(sys.argv) > 1 else '/mnt/h/mhfix/zquiinv/out'
    up = sys.argv[2] if len(sys.argv) > 2 else '/mnt/h/zc-upstream-next/3.0'
    data = json.load(open(os.path.join(inv, 'menus_per_build.json'), encoding='utf-8'))
    paths, all_paths = g255.our_menu_paths(os.path.join(ROOT, 'src', 'zquest.cpp'))
    valid = g300.paths_253()
    builds = sorted([(build_number(b), b) for b in data if build_number(b) and data[b].get('hotkeys')])
    names, runs, last = {}, {}, {}
    for num, b in builds:
        h = data[b]['hotkeys']
        for k, n in h['names'].items():
            if k == 'ZQKEY_NULL_KEY':
                continue
            names[k] = n
            last[k] = num
            for p in h['runs'].get(k, []):
                if p != 'return':
                    runs.setdefault(k, []).append(p) if p not in runs.get(k, []) else None
    texts = help_texts(up)
    grp = groups(up)
    order, group_of = [], {}
    for i, (n, l) in enumerate(grp):
        for k in l:
            if k in names:
                group_of[k] = i
                order.append(k)
    for k in names:
        if k not in group_of:
            group_of[k] = len(grp) - 1
            order.append(k)
    index = {k: i for i, k in enumerate(order)}
    nothing = []

    def action(k, gen):
        if k in COMMANDS:
            a = COMMANDS[k]
            if not a.startswith('@') and a not in valid:
                raise SystemExit('zq_gen_hotkeys: %s: no menu entry %s' % (k, a))
            return a, NEEDS.get(a, 0)
        for p in runs.get(k, []):
            if gen == 0x255:
                if p in g255.PROC_ACTIONS:
                    return g255.PROC_ACTIONS[p]
                if p in paths:
                    return paths[p], g300.ACTION_NEEDS.get(paths[p], 0)
            m = PROCS.get(p, g300.MAP.get(p))
            if m:
                a, needs = m if isinstance(m, tuple) else (m, g300.ACTION_NEEDS.get(m, 0))
                if a.startswith('@') or a in valid:
                    return a, needs
        return '', 0

    tables, rows_of = [], {}
    spans = []
    for num, b in builds:
        d = dict(data[b]['hotkeys']['defaults'])
        for k, v in LOOPS.items():
            if k in data[b]['hotkeys']['names']:
                d[k] = v
        have = data[b]['hotkeys']['names']
        rows = tuple((index[k], tuple(key_name(x) for x in d.get(k, []))) for k in order if k in have)
        if rows not in rows_of:
            rows_of[rows] = 'keys_%x_%d' % num
            tables.append((rows_of[rows], rows))
        t = rows_of[rows]
        if spans and spans[-1][0] == num[0] and spans[-1][3] == t:
            spans[-1][2] = num[1]
        else:
            spans.append([num[0], num[1], num[1], t])
    with open(OUT, 'w', encoding='utf-8', newline='\n') as f:
        w = lambda s: f.write(s + '\n')
        w("// zq_hotkeys_data.h: the hotkeys of 2.55's and 3.0's ZQuest builds: the commands, and the keys each build")
        w("// gives them. Generated by tools/zq_gen_hotkeys.py from the build inventory (each build's own source) and")
        w("// 3.0's hotkey help texts and groups: do not edit by hand.")
        w('// %d builds, %d commands, %d different key sets.' % (len(builds), len(order), len(tables)))
        w('')
        w('#pragma once')
        w('')
        w('namespace zqhk')
        w('{')
        w('')
        w('const char *const g_groups[] =\n{')
        for n, _ in grp:
            w('    %s,' % cstr(n))
        w('};')
        w('')
        w('struct command\n{\n    const char *id;         // as the config file has it')
        w('    const char *name, *help;')
        w("    int group;")
        w("    const char *action255, *action300;      // as a menu row's (zq_ui_profile.h); \"\": nothing here yet")
        w('    int needs255, needs300;\n};')
        w('')
        w('const command g_commands[] =\n{')
        for k in order:
            a, na = action(k, 0x255)
            c, nc = action(k, 0x300)
            if not c:
                nothing.append(k)
            w('    { %s, %s, %s, %d, %s, %s, 0x%x, 0x%x },' % (cstr(k), cstr(names[k]), cstr(texts.get(k, '')), group_of[k],
                                                               cstr(a), cstr(c), na, nc))
        w('};')
        w('')
        w('struct keys\n{\n    short command;\n    const char *a, *b;      // NULL: none\n};')
        w('')
        for name, rows in tables:
            w('const keys %s[] =\n{' % name)
            for k, v in rows:
                v = list(v) + [None, None]
                w('    { %d, %s, %s },' % (k, cstr(v[0]) if v[0] else 'NULL', cstr(v[1]) if v[1] else 'NULL'))
            w('};')
            w('')
        w("struct build\n{\n    int gen;                // 0x255, 0x300\n    int first, last;        // 2.55.N, 3.0.0-prerelease.N")
        w('    const keys *rows;\n    int count;\n};')
        w('')
        w('const build g_builds[] =\n{')
        for gen, a, b, t in spans:
            w('    { 0x%x, %d, %d, %s, sizeof(%s) / sizeof(%s[0]) },' % (gen, a, b, t, t, t))
        w('};')
        w('')
        w('} // namespace zqhk')
    print('%d builds, %d commands, %d key sets, %d spans -> %s' % (len(builds), len(order), len(tables), len(spans), OUT))
    print('nothing here for: %s' % ' '.join(nothing))


if __name__ == '__main__':
    main()
