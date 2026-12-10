"""Writes the source tour as one JSON file, which the portfolio's /moon/ page shows.

  python3 Tour.py --check                                  checks every stop against the source
  python3 Tour.py --check --staged                         checks only the stops that the coming commit touches
  python3 Tour.py --reviewed id id                         says that the text of these stops is right for their code
  python3 Tour.py --out tour.json [--previous old.json]    writes the tour

Each excerpt is read from the source, so code and line numbers are never stale. The words are written by hand, so
Reviewed.json holds a hash of the code that each stop's text was last read against, and the check fails when the code
has changed since. A stop whose code has moved away keeps the excerpt of the previous file. The exit code is 2 when
something is to fix, and the tour is still written.
"""
import argparse
import hashlib
import html
import json
import os
import re
import subprocess
import sys

sys.dont_write_bytecode = True
from Content import FAMILIES, ROUTES, STOPS, TRUNK

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../..'))
REVIEWED = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'Reviewed.json')
ALIASES = {
    'E': 'Engine/Source/Engine/',
    'P': 'Engine/Source/Programs/',
    'T': 'Engine/Templates/Blank/',
    'C': 'Engine/CMake/',
}
LANGUAGES = {'cmake': 'cmake', 'txt': 'cmake', 'sh': 'sh', 'toml': 'toml', 'input': 'toml'}
KEYWORDS = set(
    'if else for while do switch case break continue return const constexpr static struct class enum public private '
    'protected override final void bool float double int auto template typename using namespace new delete true false '
    'nullptr this default uint32 uint64 int32 int64 uint8 int8 operator sizeof inline virtual function endfunction '
    'foreach endforeach endif set include in do then fi uint float2 float3 float4'.split())
TOKEN = re.compile(
    r'(?P<s>"(?:\\.|[^"\\\n])*")|(?P<c>//.*|/\*.*?\*/)|(?P<m>#\s*(?:define|include|if|endif|else)\b)'
    r'|(?P<n>\b\d[\w.]*\b)|(?P<w>[A-Za-z_]\w*)')


# Names that do not belong in the tour: other engines, and the projects that only test this one
BANNED = re.compile(r'\b\w*(unreal|unity3d|godot|outpost|moon ?miner|sandbox|rover)\w*', re.IGNORECASE)


class Missing(Exception):
    """The source no longer has what a stop points at"""


def excerpt(file, start, end):
    """Returns the excerpt's path, first line number and lines"""
    path = source_path(file)
    try:
        with open(os.path.join(ROOT, path), encoding='utf-8') as opened:
            lines = opened.read().split('\n')
    except OSError:
        raise Missing(f'there is no file {path}')
    first = next((n for n, l in enumerate(lines) if start in l), None)
    if first is None:
        raise Missing(f'{path} has no line with "{start}"')
    if isinstance(end, int):
        last = first + end - 1
    elif end:
        last = next((n for n in range(first, len(lines)) if end in lines[n]), None)
    else:
        last = next((n for n in range(first, len(lines)) if lines[n] in ('}', '};', '});', ')')), None)
    if last is None:
        raise Missing(f'{path} has no "{end or "closing brace"}" after "{start}"')
    taken = lines[first:last + 1]
    while taken and not taken[-1].strip():
        taken.pop()
    indent = min(len(l) - len(l.lstrip()) for l in taken if l.strip())
    return path, first + 1, [l[indent:] for l in taken]


def colored(line, language):
    """Returns the line as HTML, its tokens in <i> tags of their kind"""
    if language != 'cpp' and re.match(r'\s*#', line):
        return f'<i class="c">{html.escape(line)}</i>'
    out, at = [], 0
    for token in TOKEN.finditer(line):
        out.append(html.escape(line[at:token.start()]))
        text, at, kind = html.escape(token.group()), token.end(), token.lastgroup
        if kind == 'w':
            word = token.group()
            kind = 'k' if word in KEYWORDS else 't' if re.match(r'[FMTSEUIC][A-Z][a-z]\w*$', word) else None
        out.append(f'<i class="{kind}">{text}</i>' if kind else text)
    out.append(html.escape(line[at:]))
    return ''.join(out)


def build(previous, reviewed):
    """Returns the tour, and the problems as pairs of a source file, or None, and what is wrong"""
    stops, problems = {}, []
    for key, stop in STOPS.items():
        old = previous.get('stops', {}).get(key)
        data = dict(t=stop['title'], x=stop['text'])
        file = source_path(stop['source'][0])
        try:
            path, number, lines = excerpt(*stop['source'])
            for text in stop['highlights']:
                if not any(text in l for l in lines):
                    problems.append((file, f'{key}: the excerpt no longer has "{text}", which is highlighted'))
            language = LANGUAGES.get(path.split('.')[-1], 'cpp')
            data['f'], data['n'] = path, number
            data['c'] = ''.join(
                f'<span class="l{" h" if any(h in l for h in stop["highlights"]) else ""}"><b>{number + i}</b>'
                f'{colored(l, language)}\n</span>' for i, l in enumerate(lines))
        except Missing as missing:
            problems.append((file, f'{key}: {missing}'))
            if not old or 'c' not in old:
                continue
            data.update({k: old[k] for k in ('f', 'n', 'c')})
        if reviewed.get(key) != fingerprint(data['c']) and not any(f == file and p.startswith(f'{key}:') for f, p in problems):
            problems.append((file, f'{key}: the code changed ({data["f"]}:{data["n"]}); is its text still right? "{stop["text"]}"'))
        for word in {m.group() for m in BANNED.finditer(' '.join([stop['title'], stop['text'], plain(data['c'])]))}:
            problems.append((file, f'{key}: says "{word}", which does not belong in the tour'))
        stops[key] = data
    routes = []
    for id, title, family, subtitle, summary, path in ROUTES:
        routes.append(dict(id=id, t=title, f=family, s=subtitle, x=summary, p=[k for k in path if k in stops]))
        problems += [(None, f'route {id}: there is no stop {k}') for k in path if k not in STOPS]
    return dict(stops=stops, routes=routes, trunk=TRUNK, fam=FAMILIES), problems


def source_path(file):
    """Returns a stop's file as a path from the repository's root"""
    alias, colon, rest = file.partition(':')
    return ALIASES[alias] + rest if colon else file


def load_json(path):
    """Returns the JSON file at path, or an empty table when there is none"""
    if not path or not os.path.exists(path):
        return {}
    with open(path, encoding='utf-8') as opened:
        return json.load(opened)


def fingerprint(code):
    """Returns a short hash of an excerpt's code, which moving it up or down its file does not change"""
    return hashlib.sha1(plain(code).encode()).hexdigest()[:12]


def mark_reviewed(tour, keys):
    """Stores that the text of the stops keys is right for their code"""
    unknown = [k for k in keys if k not in tour['stops']]
    if unknown:
        sys.exit(f'There is no stop {", ".join(unknown)}.')
    reviewed = {k: v for k, v in load_json(REVIEWED).items() if k in STOPS}
    reviewed.update({k: fingerprint(tour['stops'][k]['c']) for k in keys})
    with open(REVIEWED, 'w', encoding='utf-8') as out:
        json.dump(dict(sorted(reviewed.items())), out, indent=0)
        out.write('\n')
    print(f'Marked {len(keys)} stops as reviewed.')


def git(*arguments):
    """Returns what a git command prints"""
    return subprocess.run(['git', '-C', ROOT, *arguments], capture_output=True, text=True).stdout


def staged():
    """Returns the files that the coming commit changes"""
    return set(git('diff', '--cached', '--name-only', '--no-renames').splitlines())


def plain(code):
    """Returns an excerpt's bare code, without the line numbers"""
    return re.sub(r'<b>\d+</b>|<[^>]+>', '', code)


def report(title, items):
    """Prints the items, and adds them to the run's page on GitHub"""
    if not items:
        return
    text = '\n'.join([f'### {title}', *(f'- {item}' for item in items), ''])
    print(text)
    if os.environ.get('GITHUB_STEP_SUMMARY'):
        with open(os.environ['GITHUB_STEP_SUMMARY'], 'a', encoding='utf-8') as page:
            page.write(text + '\n')


def main():
    arguments = argparse.ArgumentParser()
    arguments.add_argument('--check', action='store_true')
    arguments.add_argument('--staged', action='store_true')
    arguments.add_argument('--reviewed', nargs='+', metavar='id')
    arguments.add_argument('--out')
    arguments.add_argument('--previous')
    arguments = arguments.parse_args()
    previous = load_json(arguments.previous)
    # For a commit, what counts is the file that goes in it
    reviewed = json.loads(git('show', ':Engine/Docs/Tour/Reviewed.json') or '{}') if arguments.staged else load_json(REVIEWED)
    tour, problems = build(previous, reviewed)
    if arguments.reviewed:
        mark_reviewed(tour, arguments.reviewed)
        return
    if arguments.staged:
        files = staged()
        if not any(f.startswith('Engine/Docs/Tour/') for f in files):
            problems = [(file, text) for file, text in problems if file in files]
    if arguments.out and not arguments.check:
        # The date is of the last change to the tour, so a push that changes nothing writes the same file
        if {k: v for k, v in previous.items() if k != 'date'} == json.loads(json.dumps(tour)):
            tour['date'] = previous.get('date', '')
        else:
            tour['date'] = git('log', '-1', '--format=%cs').strip()
        with open(arguments.out, 'w', encoding='utf-8') as out:
            json.dump(tour, out, ensure_ascii=False, separators=(',', ':'))
    report('Tour stops to fix', [text for _, text in problems])
    print(f'{len(tour["stops"])} stops, {len(tour["routes"])} routes, {len(problems)} to fix.')
    sys.exit(2 if problems else 0)


if __name__ == '__main__':
    main()
