#!/usr/bin/env python3
"""The Turkish of the game. data/tr/<file>.json says {"English": "the same in Turkish"} for data/<file>.json, data/tr/code.json for what the code itself says (Core/Tongue.h), data/tr/words.json how the things of the game are called.
tr.py            what is wrong: a key that no longer stands in the game, places that differ, an id that would be translated. Ends with 1 then. Then how many texts have no Turkish yet: those of the winter game by themselves, they are nobody's mistake but wait for somebody.
tr.py <file>     the texts of that file ("code": of the code) without Turkish, as json, to be filled in
tr.py words      the texts that name a thing of words.json and may not call it by its Turkish name; to be looked at, an ending changes a word
Run by tools/test.sh."""
import collections, glob, json, os, re, sys
os.chdir(os.path.join(os.path.dirname(os.path.realpath(__file__)), '..'))
SRC = 'engine/Source/Nefes/'
# A text has a space or begins with a capital. These don't, or look as if:
UNSEEN = {'beden', 'moves', 'nokta', 'peoples', 'strokes'}                          # whole files that nobody reads on the screen
IDS = set('forms form family helps makers marks mark has with not of to clear color good natures nature'.split())      # fields; the natures stay English in the core, which compares them
SMALL = {'count': 'unit tip name ages words heads when', 'yards': 'damp wind', 'start': 'back', 'story': 'many', 'techniques': 'miss'}       # fields with single small words that are texts
OURS = re.compile(r'^(Core/(?!Json|Defs|Elements\.h)|UI/|Game/(?!NefesTape))')       # the code that speaks to the player
NOT = set('''WhiteBrush Nefes.Arayuz Boy Guzellik Vadi Dil English Madde Dye FormA FormB Morph Gloss Heat Hard Wet Crack In Orukan Nuvali Dumae Pemso The Steam|tr/{0}: {1}'''.split()) | {
    'no such word: ', 'no such building: ', 'no such technique: ', 'a rule for no family', 'a good has this id already', 'no such good: ', 'no steps or no matter', 'its example needs ', ', which comes later', 'its example stops at ', 'its example makes ', 'no parts', 'could not save to {0}',
    'data: %s', 'Home ground', 'AEIOU', 'HOME', 'The ', 'XDG_DATA_HOME', 'Evening letter', ' from ', ' died', ' others', ' other'}
# What only the calm game, Crafting and the notebook say; everything else a player of the winter game reads:
LATER = set('techniques letters wishes compounds visitors festivals lessons rites scrolls'.split())
CALM = set('words names first now unions waits steps chapters sources wishes'.split())       # of story.json
ENDINGS = {None, 'in', 'e', 'i', 'de', 'den', 'le', 'da'}
PLACE = re.compile(r'\{(\w+)(?::(\w+))?\}')
LITERAL = re.compile(r'"((?:[^"\\\n]|\\.)*)"')

def strings(j, path=()):
    if isinstance(j, str): yield path, j
    elif isinstance(j, list):
        for k in j: yield from strings(k, path)
    elif isinstance(j, dict):
        for k, v in j.items(): yield from strings(v, path + (k,))
def looks(s): return bool(re.search('[A-Za-z]{2}', s)) and (' ' in s.strip() or bool(re.match(r'\W*[A-Z]', s)))
def is_text(file, path, s):
    if not path or path[-1] in IDS or (file, path[-1]) == ('rites', 'see') or 'natures' in path or (path[0] == 'names' and file in ('names', 'story')): return False
    return looks(s) or path[-1] in SMALL.get(file, '').split() and bool(re.match('[a-z]+$', s))
def literals():
    """Every string of the code that speaks to the player: (where, what)."""
    for p in sorted(glob.glob(SRC + '*/*.cpp') + glob.glob(SRC + '*/*.h')):
        if not OURS.match(p[len(SRC):]): continue
        for n, line in enumerate(open(p), 1):
            if re.match(r'\s*(//|\*|/\*|#)', line): continue
            line = re.sub(r'UE_C?LOG\([^;]*;', '', line)
            line = re.sub(r'("(?:[^"\\]|\\.)*")|//.*', lambda m: m[1] or '', line)
            for m in LITERAL.finditer(line):
                s = re.sub(r'\\u([0-9A-Fa-f]{4})', lambda u: chr(int(u[1], 16)), m[1])
                yield f'{p[len(SRC):]}:{n}', s.replace('\\n', '\n').replace('\\"', '"').replace('\\\\', '\\')

def main(what):
    wrong = []
    tables = {os.path.basename(p)[:-5]: json.load(open(p), object_pairs_hook=lambda all: twice(p, all, wrong)) for p in sorted(glob.glob('data/tr/*.json'))}
    words = tables.pop('words', {})
    texts, ids = collections.OrderedDict(), collections.defaultdict(set)
    for p in sorted(glob.glob('data/*.json')):
        f = os.path.basename(p)[:-5]
        if f in UNSEEN: continue
        texts[f] = collections.OrderedDict()
        for path, s in strings(json.load(open(p))): texts[f].__setitem__(s, '.'.join(path)) if is_text(f, path, s) else ids[f].add(s)
    every, code = set(), collections.OrderedDict()
    for where, s in literals():
        every.add(s)
        if looks(s) and s not in NOT and not re.search(r'%[\d.]*[a-z]', s) and not re.match(r'[A-Z][a-z]+[A-Z]|/Game|\.\./|ABC|T\u00FCrk', s): code.setdefault(s, where)
    texts['code'] = code
    people = {s for f in ('names',) for path, s in strings(json.load(open('data/names.json'))) if path[0] == 'names'}
    data = {s for f in texts if f != 'code' for s in texts[f]} | set().union(*ids.values())
    for f, table in tables.items():
        if f not in texts: wrong.append(f'data/tr/{f}.json: there is no data/{f}.json'); continue
        for english, turkish in table.items():
            at = f'data/tr/{f}.json: "{english}"'
            if english not in (every | data | {s[2:] for s in every if s.startswith('a ')} if f == 'code' else texts[f]): wrong.append(f'{at} no longer stands in the game')
            if f != 'code' and english in ids[f]: wrong.append(f'{at} is also an id in data/{f}.json, and would be translated there, too')
            if f == 'code' and english in people: wrong.append(f'{at} is also the name of a person')
            if not turkish.strip(): wrong.append(f'{at} has no Turkish')
            if {m[0] for m in PLACE.findall(english)} != {m[0] for m in PLACE.findall(turkish)}: wrong.append(f'{at} has other places than "{turkish}"')
            for m in PLACE.finditer(turkish):
                if m[2] not in ENDINGS: wrong.append(f'{at}: there is no ending "{m[2]}"')
    missing = {f: [s for s in all_ if s not in tables.get(f, {}) and (f not in ('code', 'count') or s not in tables['code'])] for f, all_ in texts.items()}
    if what == 'words':
        for f, table in tables.items():
            for english, turkish in table.items():
                for term, said in words.items():
                    if re.search(r'\b' + re.escape(term) + r's?\b', english) and said.lower()[:-1] not in turkish.lower(): print(f'{f}: {term} = {said}:  {english}  |  {turkish}')
        return 0
    if what: print(json.dumps({s: '' for s in missing[what]}, ensure_ascii=False, indent=0)); return 0
    for w in wrong: print('WRONG', w)
    winter = [f'{f}: {s}' for f, m in missing.items() if f not in LATER for s in m if f != 'story' or texts[f][s].split('.')[0] not in CALM]
    print(f'Turkish: {len(winter)} texts of the winter game are without' + ''.join('\n    ' + s for s in winter[:12]) + ('\n    ...' if len(winter) > 12 else ''))
    left = {f: len(m) for f, m in missing.items() if m}
    print(f'  in all {sum(len(t) for t in texts.values()) - sum(left.values())} of {sum(len(t) for t in texts.values())} texts; without: ' + (', '.join(f'{f} {n}' for f, n in sorted(left.items(), key=lambda x: -x[1])) or 'none'))
    return bool(wrong)
def twice(p, pairs, wrong):
    for k, n in collections.Counter(k for k, v in pairs).items():
        if n > 1: wrong.append(f'{p}: "{k}" stands there {n} times')
    return dict(pairs)
if __name__ == '__main__': sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else ''))
