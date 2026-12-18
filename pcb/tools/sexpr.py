"""Minimal S-expression reader/writer for KiCad files."""
import re

_TOKEN = re.compile(r'\s*(\(|\)|"(?:[^"\\]|\\.)*"|[^\s()"]+)')


class Q(str):
    """Quoted string atom (raw text, escapes kept as written)."""


def parse(text):
    stack, cur = [], []
    pos = 0
    n = len(text)
    while pos < n:
        m = _TOKEN.match(text, pos)
        if not m:
            break
        tok = m.group(1)
        pos = m.end()
        if tok == "(":
            stack.append(cur)
            cur = []
        elif tok == ")":
            done = cur
            cur = stack.pop()
            cur.append(done)
        elif tok.startswith('"'):
            cur.append(Q(tok[1:-1]))
        else:
            cur.append(tok)
    return cur[0] if len(cur) == 1 else cur


def dump(node, indent=0):
    if not isinstance(node, list):
        if isinstance(node, Q):
            return '"' + node + '"'
        return str(node)
    simple = all(not isinstance(x, list) for x in node)
    if simple:
        return "(" + " ".join(dump(x) for x in node) + ")"
    tab = "\t" * (indent + 1)
    parts = []
    head = []
    for x in node:
        if isinstance(x, list) or parts:
            parts.append(x)
        else:
            head.append(x)
    s = "(" + " ".join(dump(x) for x in head)
    for x in parts:
        s += "\n" + tab + dump(x, indent + 1)
    return s + "\n" + "\t" * indent + ")"


def q(s):
    return Q(str(s).replace("\\", "\\\\").replace('"', '\\"'))


def find(node, key):
    for x in node:
        if isinstance(x, list) and x and x[0] == key:
            return x
    return None


def find_all(node, key):
    return [x for x in node if isinstance(x, list) and x and x[0] == key]
