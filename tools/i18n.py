"""The mod's translations: collects every text of the mod from src/ and keeps lang/<code>.po in step.

Usage: python -I tools/i18n.py update   # add new texts to every catalog (empty), drop texts the code no longer has
       python -I tools/i18n.py check    # exit 1 if a catalog lacks a text or a translation breaks a placeholder
       python -I tools/i18n.py todo xx  # the untranslated texts of lang/xx.po as JSON (for translating)

The code says every text in German and English: Lang::tr("de", "en"), Lang::trc("context", "de", "en"),
Lang::plural(n, "de one", "en one", "de many", "en many") and, in tables, L10N("de", "en"). The English text (with the
context, if any) is the key; German and English come from the code itself, the other languages from lang/<code>.po,
which the build puts into the DLL (src/version.rc). Placeholders ({} or {0}) must match the English text.
"""
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'src')
LANG_DIR = os.path.join(ROOT, 'lang')
LANGS = ['fr', 'es', 'it', 'ru', 'pl', 'hu']
PLURAL_FORMS = {'fr': 2, 'es': 2, 'it': 2, 'hu': 2, 'ru': 3, 'pl': 3}

CALL = re.compile(r'(?<![A-Za-z0-9_])(Lang::tr|Lang::trc|Lang::plural|L10N)\s*\(')
STRING = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
PLACEHOLDER = re.compile(r'\{\{|\}\}|\{[^{}]*\}')


def unescape(s):
    out, i = [], 0
    while i < len(s):
        c = s[i]
        if c == '\\' and i + 1 < len(s):
            n = s[i + 1]
            out.append({'n': '\n', 't': '\t', '"': '"', '\\': '\\', "'": "'"}.get(n, '\\' + n))
            i += 2
        else:
            out.append(c)
            i += 1
    return ''.join(out)


def split_args(text, start):
    """The arguments of the call whose '(' is at text[start - 1], as raw source strings."""
    depth, i, args, cur = 0, start, [], []
    while i < len(text):
        c = text[i]
        if c == '"':
            m = STRING.match(text, i)
            if not m:
                return None
            cur.append(m.group(0))
            i = m.end()
            continue
        if c == "'":
            j = text.index("'", i + 2 if text[i + 1] == '\\' else i + 1)
            cur.append(text[i:j + 1])
            i = j + 1
            continue
        if c == '/' and text.startswith('//', i):
            i = text.index('\n', i)
            continue
        if c in '([{':
            depth += 1
        elif c in ')]}':
            if depth == 0:
                args.append(''.join(cur).strip())
                return args
            depth -= 1
        elif c == ',' and depth == 0:
            args.append(''.join(cur).strip())
            cur = []
            i += 1
            continue
        cur.append(c)
        i += 1
    return None


def literal(arg):
    """The text of an argument made only of string literals (adjacent ones joined), else None."""
    parts, pos = [], 0
    arg = arg.strip()
    if arg.startswith('u8'):
        arg = arg[2:]
    while pos < len(arg):
        while pos < len(arg) and arg[pos] in ' \t\r\n':
            pos += 1
        if pos == len(arg):
            break
        m = STRING.match(arg, pos)
        if not m:
            return None
        parts.append(unescape(m.group(1)))
        pos = m.end()
    return ''.join(parts) if parts else None


def collect():
    """{key: entry}; key = (context, english, english plural or None). Also a list of calls it could not read."""
    entries, odd = {}, []
    for name in sorted(os.listdir(SRC)):
        if not name.endswith(('.cpp', '.h')) or name in ('lang.h', 'lang.cpp'):
            continue
        text = open(os.path.join(SRC, name), encoding='utf-8').read()
        for m in CALL.finditer(text):
            line = text.count('\n', 0, m.start()) + 1
            args = split_args(text, m.end())
            where = f'{name}:{line}'
            if args is None:
                odd.append(f'{where}: call not readable')
                continue
            kind = m.group(1)
            if kind == 'Lang::trc':
                vals = [literal(a) for a in args[:3]]
                ctx, de, en, de_pl, en_pl = vals[0], vals[1], vals[2], None, None
            elif kind == 'Lang::plural':
                if len(args) != 5:
                    odd.append(f'{where}: plural needs n and four texts')
                    continue
                ctx = ''
                de, en, de_pl, en_pl = (literal(a) for a in args[1:5])
                if de_pl is None or en_pl is None:
                    odd.append(f'{where}: plural with texts that are not literals')
                    continue
            else:
                if len(args) != 2:
                    odd.append(f'{where}: expected two texts')
                    continue
                ctx, de_pl, en_pl = '', None, None
                de, en = literal(args[0]), literal(args[1])
            if de is None or en is None or ctx is None:
                if kind != 'Lang::tr':   # tr(x.de, x.en) on a table of L10N rows is fine
                    odd.append(f'{where}: texts that are not literals')
                continue
            key = (ctx, en, en_pl)
            e = entries.setdefault(key, {'de': [], 'refs': []})
            shown = de if de_pl is None else f'{de} | {de_pl}'
            if shown not in e['de']:
                e['de'].append(shown)
            e['refs'].append(where)
    return entries, odd


def po_quote(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n').replace('\t', '\\t') + '"'


def po_unquote(s):
    s = s.strip()
    assert s.startswith('"') and s.endswith('"'), s
    return unescape(s[1:-1])


def read_po(path):
    """{key: [forms]} of a catalog; key as in collect()."""
    out = {}
    if not os.path.exists(path):
        return out
    cur, field = {}, None

    def flush():
        if 'msgid' in cur and cur['msgid']:
            key = (cur.get('msgctxt', ''), cur['msgid'], cur.get('msgid_plural'))
            if key[2] is None:
                forms = [cur.get('msgstr', '')]
            else:
                forms = [cur.get(f'msgstr[{i}]', '') for i in range(max(
                    [int(k[7:-1]) + 1 for k in cur if k.startswith('msgstr[')] or [0]))]
            out[key] = forms
        cur.clear()

    for raw in open(path, encoding='utf-8'):
        line = raw.rstrip('\n')
        if not line.strip():
            flush()
            field = None
            continue
        if line.startswith('#'):
            continue
        if line.startswith('"'):
            cur[field] += po_unquote(line)
            continue
        field, _, value = line.partition(' ')
        if field == 'msgid' and 'msgid' in cur:
            flush()
        cur[field] = po_unquote(value)
    flush()
    return out


def write_po(path, code, entries, old):
    lines = [f'# Sacred2A11y: the mod\'s texts in "{code}". Key: the English text (msgid); "# de:" is the German.',
             '# Placeholders like {} or {0} must stay. Made by tools/i18n.py update; translations are kept.', '']
    for key, e in entries.items():
        ctx, en, en_pl = key
        lines.append('#: ' + ' '.join(e['refs'][:4]))
        for de in e['de']:
            lines.append('# de: ' + de.replace('\n', '\\n'))
        if ctx:
            lines.append('msgctxt ' + po_quote(ctx))
        lines.append('msgid ' + po_quote(en))
        forms = old.get(key)
        if en_pl is None:
            lines.append('msgstr ' + po_quote(forms[0] if forms else ''))
        else:
            lines.append('msgid_plural ' + po_quote(en_pl))
            n = PLURAL_FORMS[code]
            for i in range(n):
                lines.append(f'msgstr[{i}] ' + po_quote(forms[i] if forms and i < len(forms) else ''))
        lines.append('')
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(lines))


def placeholders(s):
    """The placeholders without their position numbers: "{1} {0:.0f}" fits "{} {:.0f}" (a translation may reorder)."""
    return sorted(re.sub(r'^\{\d+', '{', p) for p in PLACEHOLDER.findall(s) if p not in ('{{', '}}'))


def main():
    cmd = sys.argv[1] if len(sys.argv) > 1 else 'check'
    entries, odd = collect()
    sys.stdout.reconfigure(encoding='utf-8')
    if cmd == 'update':
        os.makedirs(LANG_DIR, exist_ok=True)
        for code in LANGS:
            path = os.path.join(LANG_DIR, f'{code}.po')
            write_po(path, code, entries, read_po(path))
        print(f'{len(entries)} texts in {len(LANGS)} catalogs')
        for o in odd:
            print('note:', o)
        return 0
    if cmd == 'todo':
        code = sys.argv[2]
        po = read_po(os.path.join(LANG_DIR, f'{code}.po'))
        todo = [{'context': k[0], 'en': k[1], 'en_plural': k[2], 'de': e['de'], 'where': e['refs'][:2]}
                for k, e in entries.items() if not all(po.get(k, ['']))]
        print(json.dumps(todo, ensure_ascii=False, indent=1))
        return 0
    if cmd == 'import':
        # import <code> <file.json>: [{"context": "", "en": "...", "en_plural": null, "forms": ["..."]}, ...]
        code, src = sys.argv[2], sys.argv[3]
        path = os.path.join(LANG_DIR, f'{code}.po')
        po = read_po(path)
        n = 0
        for t in json.load(open(src, encoding='utf-8')):
            key = (t.get('context') or '', t['en'], t.get('en_plural'))
            if key not in entries:
                print('not in the source:', key[1])
                continue
            forms = t['forms'] if isinstance(t['forms'], list) else [t['forms']]
            if all(forms):
                po[key] = forms
                n += 1
        write_po(path, code, entries, po)
        print(f'{code}: {n} translations taken')
        return 0
    errors = [f'source: {o}' for o in odd]
    # The same English text with different German texts: one translation must fit them all (else use trc).
    for code in LANGS:
        po = read_po(os.path.join(LANG_DIR, f'{code}.po'))
        for key, e in entries.items():
            forms = po.get(key)
            if not forms or not all(forms):
                errors.append(f'{code}: missing: {key[1]!r} ({e["refs"][0]})')
                continue
            want = placeholders(key[1])
            for f in forms:
                if placeholders(f) != want:
                    errors.append(f'{code}: placeholders differ: {key[1]!r} -> {f!r}')
            if key[2] is not None and len(forms) != PLURAL_FORMS[code]:
                errors.append(f'{code}: {len(forms)} plural forms instead of {PLURAL_FORMS[code]}: {key[1]!r}')
    for e in errors[:200]:
        print(e)
    print(f'{len(entries)} texts, {len(errors)} problems')
    return 1 if errors else 0


if __name__ == '__main__':
    sys.exit(main())
