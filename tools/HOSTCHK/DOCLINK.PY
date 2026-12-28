#!/usr/bin/env python3
"""Check links, images and anchors in every tracked Markdown file (stdlib only).

Checks relative links and images against the tracked tree (case-sensitive),
HTML href/src attributes, #anchors against GitHub heading slugs, and
https://github.com/astrobleem/oemdisplay-tandy/blob|tree/main/... links.
Fenced code and inline code spans are ignored. External URLs are not fetched.

Usage: python3 -B tools/HOSTCHK/DOCLINK.PY [--self-test]
Exit 0 when every link resolves, 1 with file:line for each failure, 2 on usage error.
"""
import argparse
import posixpath
import re
import subprocess
import sys
from pathlib import Path
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parents[2]
GITHUB_PREFIX = 'https://github.com/astrobleem/oemdisplay-tandy/'
FENCE_RE = re.compile(r'^ {0,3}(`{3,}|~{3,})')
CLOSE_RE = re.compile(r'^ {0,3}(`{3,}|~{3,})[ \t]*$')
CODE_SPAN_RE = re.compile(r'(`+).+?\1')
HEADING_RE = re.compile(r'^ {0,3}#{1,6}(?:[ \t]+(.*?))?(?:[ \t]+#+)?[ \t]*$')
SETEXT_RE = re.compile(r'^ {0,3}(=+|-+)[ \t]*$')
ID_RE = re.compile(r'''\b(?:id|name)\s*=\s*["']([^"']+)["']''', re.I)
INLINE_RE = re.compile(r'\]\(\s*(<[^>]*>|[^)\s]+)')
REFDEF_RE = re.compile(r'^ {0,3}\[[^\]]+\]:\s*(<[^>]*>|\S+)')
HTML_RE = re.compile(r'''\b(?:href|src)\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s"'>]+))''', re.I)
SCHEME_RE = re.compile(r'^[A-Za-z][A-Za-z0-9+.-]*:')
LINE_ANCHOR_RE = re.compile(r'^L\d+(C\d+)?(-L\d+(C\d+)?)?$')


def visible(text):
    """Yield (lineno, line) outside fenced blocks, with inline code spans blanked."""
    fence = None
    for number, line in enumerate(text.splitlines(), 1):
        if fence is None:
            opening = FENCE_RE.match(line)
            if opening:
                fence = opening.group(1)
                continue
        else:
            closing = CLOSE_RE.match(line)
            if closing and closing.group(1)[0] == fence[0] and len(closing.group(1)) >= len(fence):
                fence = None
            continue
        yield number, CODE_SPAN_RE.sub(lambda m: ' ' * len(m.group(0)), line)


def github_slug(heading):
    heading = re.sub(r'<[^>]+>', '', heading)
    heading = re.sub(r'!?\[([^\]]*)\]\([^)]*\)', r'\1', heading)
    heading = heading.replace('`', '').strip().lower()
    out = []
    for ch in heading:
        if ch in ' \t':
            out.append('-')
        elif ch in '-_' or ch.isalnum():
            out.append(ch)
    return ''.join(out)


def anchors_of(text):
    """Return the set of anchors GitHub generates for one Markdown file."""
    rows = list(visible(text))
    seen, anchors = {}, set()
    for index, (_, line) in enumerate(rows):
        heading = None
        match = HEADING_RE.match(line)
        if match:
            heading = match.group(1) or ''
        elif index and rows[index - 1][1].strip() and SETEXT_RE.match(line) \
                and not HEADING_RE.match(rows[index - 1][1]):
            heading = rows[index - 1][1].strip()
        if heading is not None:
            slug = github_slug(heading)
            if slug:
                count = seen.get(slug, 0)
                seen[slug] = count + 1
                anchors.add(slug if count == 0 else '%s-%d' % (slug, count))
        for found in ID_RE.findall(line):
            anchors.add(found)
    return anchors


def targets(line):
    """Yield every link, image, reference or HTML target on one visible line."""
    for match in INLINE_RE.finditer(line):
        yield match.group(1)
    match = REFDEF_RE.match(line)
    if match:
        yield match.group(1)
    for match in HTML_RE.finditer(line):
        yield next(group for group in match.groups() if group is not None)


class Tree:
    def __init__(self, tracked):
        self.files = set(tracked)
        self.dirs = set()
        for name in tracked:
            parent = posixpath.dirname(name)
            while parent:
                self.dirs.add(parent)
                parent = posixpath.dirname(parent)
        self.lower = {}
        for name in list(self.files) + list(self.dirs):
            self.lower.setdefault(name.lower(), name)
        self.anchor_cache = {}

    def anchors(self, name, sources):
        if name not in self.anchor_cache:
            self.anchor_cache[name] = anchors_of(sources[name])
        return self.anchor_cache[name]

    def hint(self, path):
        other = self.lower.get(path.lower())
        return ' (case differs: %s)' % other if other and other != path else ''

    def resolve(self, source, target, sources):
        """Return None when the target is fine, else a short problem string."""
        target = target.strip()
        if target.startswith('<') and target.endswith('>'):
            target = target[1:-1]
        if target.startswith('//') or SCHEME_RE.match(target) and not target.startswith(GITHUB_PREFIX):
            return None
        target = unquote(target)
        if target.startswith(GITHUB_PREFIX):
            rest = target[len(GITHUB_PREFIX):]
            if not rest.startswith(('blob/main/', 'tree/main/')):
                return None
            kind, _, rest = rest.partition('/')
            rest = rest.split('/', 1)[1]
            path, _, fragment = rest.partition('#')
            path = path.split('?', 1)[0].strip('/')
            if kind == 'tree':
                return None if path in self.dirs or path == '' else 'github tree path not in repository: %s' % path
            if path not in self.files:
                return 'github blob path not in repository: %s%s' % (path, self.hint(path))
            return self.check_fragment(path, fragment, sources)
        path, _, fragment = target.partition('#')
        path = path.split('?', 1)[0]
        if path == '':
            return self.check_fragment(source, fragment, sources)
        if path.startswith('/'):
            joined = path.lstrip('/')
        else:
            joined = posixpath.join(posixpath.dirname(source), path)
        normal = posixpath.normpath(joined) if joined else ''
        if normal in ('', '.'):
            return None
        if normal.startswith('../') or normal == '..':
            return 'link leaves the repository: %s' % path
        if normal in self.dirs:
            return None
        if normal not in self.files:
            return 'missing path: %s%s' % (normal, self.hint(normal))
        return self.check_fragment(normal, fragment, sources)

    def check_fragment(self, path, fragment, sources):
        if not fragment or not path.lower().endswith('.md') or LINE_ANCHOR_RE.match(fragment):
            return None
        if fragment in self.anchors(path, sources):
            return None
        lowered = {a.lower(): a for a in self.anchors(path, sources)}
        hint = ' (case differs: %s)' % lowered[fragment.lower()] if fragment.lower() in lowered else ''
        return 'bad anchor #%s in %s%s' % (fragment, path, hint)


def check_documents(sources, tracked):
    """sources maps each Markdown path to its text. Return (failures, link_count)."""
    tree = Tree(tracked)
    failures, count = [], 0
    for name in sorted(sources):
        for number, line in visible(sources[name]):
            for target in targets(line):
                count += 1
                problem = tree.resolve(name, target, sources)
                if problem:
                    failures.append((name, number, target, problem))
    return failures, count


def tracked_files():
    # New files count before they are added, so the check is useful while writing.
    result = subprocess.run(['git', '-C', str(ROOT), 'ls-files', '-z', '--cached', '--others', '--exclude-standard'],
                            capture_output=True, text=True)
    if result.returncode:
        raise SystemExit('DOCLINK: git ls-files failed: ' + result.stderr.strip())
    return [name for name in result.stdout.split('\0') if name and (ROOT / name).is_file()]


def self_test():
    tracked = ['docs/A.MD', 'docs/B.MD', 'docs/images/Pic.PNG', 'docs/sub/C.md']
    sources = {
        'docs/A.MD': '\n'.join([
            '# Title',                                           # 1
            '[good](B.MD#section-two) [dup](B.MD#section-two-1)',  # 2
            '[missing](NOPE.MD)',                                 # 3
            '[wrong case](b.md)',                                 # 4
            '[bad anchor](B.MD#nope)',                            # 5
            '![image](images/Pic.PNG) ![image](images/pic.png)',  # 6
            '```',                                                # 7
            '[fenced](NOPE2.MD)',                                 # 8
            '```',                                                # 9
            '`[inline](NOPE3.MD)` and <img src="images/Pic.PNG">', # 10
            '<a href="B.MD#Section-Two">case anchor</a>',         # 11
            '[github](https://github.com/astrobleem/oemdisplay-tandy/blob/main/docs/B.MD#section-two)',  # 12
            '[github missing](https://github.com/astrobleem/oemdisplay-tandy/blob/main/docs/GONE.MD)',  # 13
            '[external](https://example.org/NOPE.MD) [sub](sub/C.md#c-heading) [self](#title)',  # 14
        ]),
        'docs/B.MD': '## Section Two\n\n## Section Two\n',
        'docs/sub/C.md': '# C heading\n',
    }
    expected = {
        (3, 'missing path: docs/NOPE.MD'),
        (4, 'missing path: docs/b.md (case differs: docs/B.MD)'),
        (5, 'bad anchor #nope in docs/B.MD'),
        (6, 'missing path: docs/images/pic.png (case differs: docs/images/Pic.PNG)'),
        (11, 'bad anchor #Section-Two in docs/B.MD (case differs: section-two)'),
        (13, 'github blob path not in repository: docs/GONE.MD'),
    }
    failures, count = check_documents(sources, tracked)
    got = {(number, problem) for _, number, _, problem in failures}
    if got != expected:
        for item in sorted(got ^ expected):
            print('self-test mismatch:', item, file=sys.stderr)
        return 1
    for item in sorted(got):
        print('self-test caught: line %d: %s' % item)
    print('DOCLINK self-test PASS: %d failures caught, %d links checked' % (len(got), count))
    return 0


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--self-test', action='store_true', help='prove the checker catches known bad links')
    args = parser.parse_args(argv)
    if args.self_test:
        return self_test()
    tracked = tracked_files()
    sources = {}
    for name in tracked:
        if name.lower().endswith('.md'):
            sources[name] = (ROOT / name).read_text(encoding='utf-8', errors='surrogateescape')
    failures, count = check_documents(sources, tracked)
    for name, number, target, problem in failures:
        print('%s:%d: %s [%s]' % (name, number, problem, target))
    if failures:
        print('DOCLINK FAIL: %d problem(s) in %d markdown files' % (len(failures), len(sources)))
        return 1
    print('DOCLINK PASS: %d markdown files, %d links checked' % (len(sources), count))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
