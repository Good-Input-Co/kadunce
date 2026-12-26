#!/usr/bin/env python3
"""Checks that each on-screen text is given as many values as it has places.

  python3 tools/word_places.py [FOLDER]

A text with places (%1, %2) and the values put in them have to match. KI18n
shows a text given too many values with "(I18N_EXCESS_ARGUMENTS_SUPPLIED)"
behind it, and one given too few with "(I18N_ARGUMENT_MISSING)" in it, on the
person's screen. The same holds for a translation in a .po file whose places
differ from the English text's.

Reads the C++, QML and JavaScript files git tracks, tests left out, and the
.po files. A text that isn't written out in the call can't be checked and is
counted. Needs nothing but Python.
"""
import re
import subprocess
import sys
from pathlib import Path

CALL = re.compile(r"(?:ki|kxi|kli|xi|i)18n(d?)(c?)(p?)$")
# Shuffle's own names for KI18n's calls: (values before the text, plural).
OWN = {"kde": (2, False), "lockWords": (1, False), "logoutWords": (1, False), "logoutCounted": (1, True)}
LATER = re.compile(r"(?:ki|kxi|kli)18n")
QT = {"qsTr": 0, "qsTranslate": 1, "tr": 0}
TOKEN = re.compile(r"""
    (?P<space>\s+|//[^\n]*|/\*.*?\*/)
  | (?P<raw>(?:u8|[uUL])?R"(?P<tag>[^()\s\\]{0,16})\((?P<body>.*?)\)(?P=tag)")
  | (?P<text>(?:u8|[uUL])?"(?:[^"\\\n]|\\.)*"|'(?:[^'\\\n]|\\.)*'|`(?:[^`\\]|\\.)*`)
  | (?P<name>[A-Za-z_$][\w$]*)
  | (?P<number>\d[\w.']*)
  | (?P<sign>[=!]==?|&&|\|\||=>|->|::|.)
""", re.VERBOSE | re.DOTALL)
REGEX = re.compile(r"/(?:[^/\\\n\[]|\\.|\[(?:[^\]\\\n]|\\.)*\])+/[a-z]*")
PLACE = re.compile(r"%(\d{1,2})")


def tokens(code, script):
    """(kind, value, position), without spaces and comments."""
    found, at = [], 0
    while at < len(code):
        # A slash where a value is due begins a pattern in JavaScript.
        if script and code[at] == "/" and code[at + 1:at + 2] not in ("/", "*") \
                and (not found or found[-1][1] in tuple("(,=:[!&|?{};+") + ("&&", "||", "=>", "return", "==", "===")):
            pattern = REGEX.match(code, at)
            if pattern:
                found.append(("number", pattern.group(0), at))
                at = pattern.end()
                continue
        match = TOKEN.match(code, at)
        kind = match.lastgroup if match.lastgroup not in ("tag", "body") else "raw"
        if match.group("raw") is not None:
            found.append(("text", match.group("body"), at))
        elif kind == "text":
            value = match.group("text")
            quote = min(value.find(q) for q in "\"'`" if q in value)
            found.append(("text", value[quote + 1:-1], at))
        elif kind != "space":
            found.append((kind, match.group(0), at))
        at = match.end()
    return found


def arguments(found, start):
    """The arguments of the call whose bracket opens at start, and where it ends."""
    depth, parts, current, at = 0, [], [], start
    while at < len(found):
        kind, value, _ = found[at]
        if kind == "sign" and value in "([{":
            depth += 1
            if depth > 1:
                current.append(found[at])
        elif kind == "sign" and value in ")]}":
            depth -= 1
            if depth == 0:
                if current:
                    parts.append(current)
                return parts, at
            current.append(found[at])
        elif depth == 1 and value == "," and kind == "sign":
            parts.append(current)
            current = []
        else:
            current.append(found[at])
        at += 1
    return parts, at


def texts(argument):
    """Every text one argument can be, or None where it isn't written out."""
    while argument and argument[0][1] == "(" and arguments(argument, 0)[1] == len(argument) - 1:
        argument = argument[1:-1]
    depth, asks, colon = 0, None, None
    for at, (kind, value, _) in enumerate(argument):
        if kind != "sign":
            continue
        if value in "([{":
            depth += 1
        elif value in ")]}":
            depth -= 1
        elif depth == 0 and value == "?" and asks is None:
            asks, nested = at, 0
        elif depth == 0 and value == "?":
            nested += 1
        elif depth == 0 and value == ":" and asks is not None and colon is None:
            if nested:
                nested -= 1
            else:
                colon = at
    if asks is not None and colon is not None:
        one, other = texts(argument[asks + 1:colon]), texts(argument[colon + 1:])
        return None if one is None or other is None else one + other
    if not argument or any(k != "text" and v != "+" for k, v, _ in argument):
        return None
    return ["".join(v for k, v, _ in argument if k == "text")]


def places(text):
    return {int(n) for n in PLACE.findall(text)} - {0}


def chained(found, at, name):
    """How many values the .name(...) calls after a call hand over, and where they end."""
    count = 0
    while at + 2 < len(found) and found[at + 1][1] == "." and found[at + 2][0] == "name":
        if found[at + 2][1] not in (name, "withPlural", "withDomain", "withContext", "withFormat"):
            break
        parts, end = arguments(found, at + 3)
        if found[at + 2][1] == name:
            # Qt's arg() takes several texts at once; subs() takes one value and its format.
            count += len(parts) if name == "arg" and all(len(p) > 1 or p[0][0] != "number" for p in parts) else 1
        at = end
    return count, at


def wrong(text, count, plural):
    asked = places(text) | ({1} if plural else set())
    most = max(asked, default=0)
    if asked != set(range(1, most + 1)):
        return "skips a place"
    if count > most:
        return f"has {most} places and is given {count} values"
    if count < most:
        return f"has {most} places and is given only {count} values"
    return None


def check_code(path, code):
    problems, unread, read = [], 0, 0
    found = tokens(code, path.suffix in (".qml", ".js", ".mjs"))
    for at, (kind, value, position) in enumerate(found[:-1]):
        if kind != "name" or found[at + 1][1] != "(":
            continue
        if at and found[at - 1][1] in ("function", "QString", "KLocalizedString", "auto"):
            continue  # the call being defined
        call = CALL.match(value)
        if call:
            domain, context, plural = (bool(g) for g in call.groups())
            first = domain + context
        elif value in OWN:
            first, plural = OWN[value]
        elif value in QT and (value != "tr" or path.suffix not in (".qml", ".js", ".mjs")):
            first, plural = QT[value], False
        else:
            continue
        parts, end = arguments(found, at + 1)
        if len(parts) <= first + plural:
            continue
        spoken = [texts(p) for p in parts[first:first + 1 + plural]]
        if value in QT:
            count, after = chained(found, end, "arg")
        elif LATER.match(value):
            count, after = chained(found, end, "subs")
            if count == 0 and found[after + 1:after + 2] and found[after + 1][1] != ".":
                unread += 1  # its values are handed over elsewhere
                continue
        else:
            count = len(parts) - first - 1 - plural
        # The plural form is the one that has to name every place; the form for
        # one may say "a file" for "%1 file".
        if spoken[-1] is None:
            unread += 1
            continue
        read += 1
        line = code.count("\n", 0, position) + 1
        for text in spoken[-1]:
            if value in QT and "%n" in text:
                continue
            fault = wrong(text, count, plural)
            if fault:
                problems.append(f"{path}:{line}: \"{text}\" {fault}")
        for text in (spoken[0] or []) if plural else []:
            if places(text) - {1} != set(range(2, count + 1)):
                problems.append(f"{path}:{line}: \"{text}\" and its plural name different places")
    return problems, unread, read


def check_po(path, text):
    """Every translation in use names the places its English text names."""
    problems, entry, field, fuzzy, start = [], {}, None, False, 0
    for number, line in enumerate(text.splitlines() + [""], 1):
        match = re.match(r'(msgctxt|msgid_plural|msgid|msgstr(?:\[\d\])?)\s+"(.*)"\s*$', line)
        if line.startswith("#,") and "fuzzy" in line:
            fuzzy = True
        elif match:
            field = match.group(1)
            entry[field] = match.group(2)
            start = start or number
        elif line.startswith('"') and field:
            entry[field] += line.strip()[1:-1]
        elif not line.strip():
            if entry.get("msgid") and not fuzzy:
                plural = "msgid_plural" in entry
                asked = places(entry["msgid"]) | places(entry.get("msgid_plural", ""))
                for name, said in entry.items():
                    if not name.startswith("msgstr") or not said:
                        continue
                    if places(said) | ({1} if plural else set()) != asked | ({1} if plural else set()):
                        problems.append(f"{path}:{start}: \"{said}\" names other places than \"{entry['msgid']}\"")
            entry, field, fuzzy, start = {}, None, False, 0
    return problems


def main():
    root = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent)
    listed = subprocess.run(["git", "ls-files", "-z"], cwd=root, check=True,
                            capture_output=True, text=True).stdout.split("\0")
    problems, unread, read, translated = [], 0, 0, 0
    for name in sorted(filter(None, listed)):
        path = Path(name)
        if set(path.parts[:-1]) & {"tests", "autotests", "third-party", "3rdparty"} or not (root / name).is_file():
            continue
        if path.suffix in (".qml", ".js", ".mjs", ".cpp", ".h"):
            found, passed, checked = check_code(path, (root / name).read_text(encoding="utf-8", errors="replace"))
            problems += found
            unread += passed
            read += checked
        elif path.suffix == ".po":
            problems += check_po(path, (root / name).read_text(encoding="utf-8"))
            translated += 1
    if problems:
        print("word places: " + "\nword places: ".join(problems), file=sys.stderr)
        return 1
    print(f"word places: {read} texts and {translated} translation files match their values"
          + (f"; {unread} written elsewhere, not checked" if unread else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
