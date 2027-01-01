#!/usr/bin/env python3
"""Guard the small canonical read set without interpreting archived evidence."""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
DOC_INDEX = ROOT / "docs" / "README.md"
ARCHIVE_INDEX = ROOT / "docs" / "archive" / "README.md"
errors: list[str] = []


def tracked_documents() -> list[str]:
    result = subprocess.run(
        ["git", "ls-files", "--", "*.md", "*.txt"],
        cwd=ROOT,
        check=True,
        text=True,
        capture_output=True,
    )
    documents = []
    root_docs = {
        "AGENTS.md",
        "CHANGELOG.md",
        "CLAUDE.md",
        "README.md",
        "THIRD_PARTY_NOTICES.md",
        "TRADEMARKS.md",
    }
    for path in result.stdout.splitlines():
        if Path(path).name == "CMakeLists.txt" or path.startswith("LICENSES/"):
            continue
        if path in root_docs or path.startswith("docs/"):
            documents.append(path)
        elif path.endswith("/README.md") and path.split("/", 1)[0] in {
            "packaging",
            "tests",
        }:
            documents.append(path)
        elif path.endswith("/THIRD_PARTY.md"):
            documents.append(path)
    return documents


# Each subject has one owner (docs/README.md § Routing). These are the owners,
# and the documents whose subjects moved elsewhere must not come back.
REQUIRED_DOCUMENTS = [
    "AGENTS.md",
    "CLAUDE.md",
    "README.md",
    "docs/TRADEMARKS.md",
    "docs/README.md",
    "docs/ARCHITECTURE.md",
    "docs/CARD-LIFECYCLE.md",
    "docs/INPUT.md",
    "docs/DECISIONS.md",
    "docs/LIMITATIONS.md",
    "docs/TESTING.md",
    "docs/TERMINOLOGY.md",
    "docs/ITASCA-VISUAL-LANGUAGE.md",
    "docs/TETTEGOUCHE-CONTEXT.md",
    "docs/UPSTREAM.md",
]
PRIVATE_RECORD = "the private suite record (../shuffle/docs/suite)"
RETIRED_DOCUMENTS = {
    "SWARM.md": PRIVATE_RECORD,
    "docs/ROADMAP-CC.md": PRIVATE_RECORD,
    "docs/ROADMAP-CONTEXT.md": PRIVATE_RECORD,
    "docs/CURRENT_STATE.md": PRIVATE_RECORD,
    "docs/archive": PRIVATE_RECORD,
    "docs/PRODUCT-CONTRACT.md": "docs/INPUT.md and CARD-LIFECYCLE.md",
    "docs/EXPERIENCE-AUDIT.md": "Git history",
    "docs/KNOWN-ISSUES.md": "docs/LIMITATIONS.md",
    "docs/ROADMAP.md": "docs/LIMITATIONS.md and the private suite record",
    "docs/SHUFFLE-KEYBOARD-1.0-CONCEPT.md": "the shuffle-keyboard repository",
    "docs/KADUNCE-TABLE-1.0-CONCEPT.md": "docs/TABLE.md",
    "tests/unload-probe/README.md": "docs/TESTING.md",
    "patches/kwin/package/README.md": "Git history",
    "patches/kwin/README.md": "Git history",
}


def check_required_documents() -> None:
    for path in REQUIRED_DOCUMENTS:
        if not (ROOT / path).is_file():
            errors.append(f"required document {path} is missing")
    for path, owner in RETIRED_DOCUMENTS.items():
        if (ROOT / path).exists():
            errors.append(f"{path} was retired; its subject belongs to {owner}")


def index_mentions(path: str, text: str) -> bool:
    candidates = {path, Path(path).name}
    if path.startswith("docs/"):
        candidates.add(path.removeprefix("docs/"))
    else:
        candidates.add(f"../{path}")
    if Path(path).name == "README.md" and "/" in path and not path.startswith("docs/"):
        candidates.discard("README.md")
    return any(candidate in text for candidate in candidates)


def check_index_coverage() -> None:
    main_index = DOC_INDEX.read_text()
    # Archived evidence is kept privately; a checkout may carry none.
    archive_index = ARCHIVE_INDEX.read_text() if ARCHIVE_INDEX.exists() else ""
    for path in tracked_documents():
        if path.startswith("docs/archive/") and path != "docs/archive/README.md":
            if not index_mentions(path, archive_index):
                errors.append(f"archive index does not cover {path}")
        elif not index_mentions(path, main_index):
            errors.append(f"documentation index does not cover {path}")


def check_archive_authority() -> None:
    evidence_link = re.compile(
        r"(?:docs/)?archive/(?!README\.md\b)[^\s)`\]]+\.(?:md|txt)", re.IGNORECASE
    )
    for path in tracked_documents():
        if path.startswith("docs/archive/") or path == "docs/README.md":
            continue
        text = (ROOT / path).read_text()
        for match in evidence_link.finditer(text):
            errors.append(
                f"{path} treats archived evidence as a live reference: {match.group(0)}"
            )




def check_retired_vocabulary() -> None:
    """Catch the retired workspace term across a line break.

    tests/verify-source.sh greps line by line, so a wrapped "Card\nLine" reads
    as two innocent words. This check joins wrapped lines before matching.
    Layer 3 keeps three installed spellings that Block 10b retires together.
    """
    frozen = re.compile(r"showCardLine|cardLine")
    retired = re.compile(r"card\s+line", re.IGNORECASE)
    for path in tracked_documents():
        if path.startswith("docs/archive/") or path == "docs/TERMINOLOGY.md":
            continue
        text = (ROOT / path).read_text()
        for match in retired.finditer(text):
            if "\n" not in match.group(0):
                continue  # already covered, case-sensitively, by verify-source.sh
            line = text.count("\n", 0, match.start()) + 1
            context = text[max(0, match.start() - 40):match.end() + 40]
            if frozen.search(context):
                continue
            errors.append(
                f"{path}:{line} carries the retired workspace term across a line break"
            )


def check_retired_sizing_name() -> None:
    """Catch Solo's earlier name. Active means only the card in use; a display
    is sized Solo or Connected. Matched across a line break, case-sensitively.
    """
    retired = re.compile(r"\bsized\s+" + "Act" + r"ive\b")
    for path in tracked_documents():
        if path.startswith("docs/archive/"):
            continue
        text = (ROOT / path).read_text()
        for match in retired.finditer(text):
            line = text.count("\n", 0, match.start()) + 1
            errors.append(f"{path}:{line} names a display's sizing Active; it is Solo")




# Live documents regrow when history is appended instead of filed. A document
# over its budget is trimmed, and the removed text lives in Git history. The
# budgets are each document's size after the 27 September cleanup plus about a
# tenth; a budget is raised only with the maintainer's agreement.
WORD_BUDGETS = {
    "AGENTS.md": 1125,
    "CLAUDE.md": 80,
    "docs/README.md": 475,
    "docs/DECISIONS.md": 5450,
    "docs/CARD-LIFECYCLE.md": 4600,
    "docs/INPUT.md": 2050,
    "docs/TESTING.md": 3300,
}
LIVE_WORD_BUDGET = 33450


def word_count(text: str) -> int:
    # Words people read: HTML markup, such as the README's pictures, is not counted.
    return len(re.sub(r"<[^>]+>", " ", text).split())


def check_word_budgets() -> None:
    total = 0
    for path in tracked_documents():
        if path.startswith("docs/archive/") or not (ROOT / path).exists():
            continue
        words = word_count((ROOT / path).read_text())
        total += words
        budget = WORD_BUDGETS.get(path)
        if budget is not None and words > budget:
            errors.append(
                f"{path} has {words} words; budget is {budget}. Trim it; "
                "removed text lives in Git history"
            )
    if total > LIVE_WORD_BUDGET:
        errors.append(
            f"live documents total {total} words; budget is {LIVE_WORD_BUDGET}"
        )




# What other programs, settings and hands reach must be on a page. These are
# not: Kadunce's own records, choices only an older layout read, and names of
# KWin's.
NOT_ON_A_PAGE = {
    "DisplayIdentity", "SizingDisplays", "NaturalWidths", "NamedDesktops",
    "PinnedDesktops", "AnyDisplay", "WholeViews", "JoinOpener",
    "BorderActivate", "TopLeft", "ElectricBorders", "Effect-overview",
    "overviewEnabled", "Plugins",
}
KEY_NAMES = {
    "BracketLeft": "Meta+[", "BracketRight": "Meta+]", "PageUp": "PgUp",
    "PageDown": "PgDown", "Backtab": "Shift+Tab",
    "Return": "Enter",
}


def check_named_interface() -> None:
    """Every call, settings key and shortcut in the source is on a page."""
    source = ROOT / "native" / "src"
    code = "\n".join(
        path.read_text() for path in sorted(source.glob("*")) if path.suffix in {".cpp", ".h"}
    )
    pages = "\n".join(
        (ROOT / path).read_text() for path in tracked_documents() if (ROOT / path).exists()
    )

    def named(name: str, text: str) -> bool:
        return re.search(rf"(?<![\w-]){re.escape(name)}(?![\w-])", text) is not None

    calls = set(re.findall(r"Q_SCRIPTABLE[^;(]*?(\w+)\(", code))
    settings = set(re.findall(
        r'(?:readEntry|writeEntry|hasKey|hold|group)\(\s*(?:QStringLiteral\(\s*)?"([\w-]+)"', code
    ))
    for kind, names in (("D-Bus call", calls), ("settings key", settings)):
        if len(names) < 10:
            errors.append(f"found too few {kind}s in native/src to check the pages by")
        for name in sorted(names - NOT_ON_A_PAGE):
            if not named(name, pages):
                errors.append(f"no page names the {kind} {name}")
    controls = (ROOT / "docs" / "INPUT.md").read_text()
    keys = set(re.findall(r"Qt::Key_(\w+)", (source / "KadunceKeys.h").read_text()))
    if len(keys) < 10:
        errors.append("found too few keys in KadunceKeys.h to check docs/INPUT.md by")
    for key in sorted(keys):
        name = KEY_NAMES.get(key, key)
        found = name in controls if "+" in name else named(name, controls)
        if not found:
            errors.append(f"docs/INPUT.md does not name the key {name}")


def git(*args: str) -> str:
    return subprocess.run(
        ["git", *args], cwd=ROOT, text=True, capture_output=True
    ).stdout.strip()


def check_pages_follow_code() -> None:
    """A branch that changes the program changes a page, or says why not.

    A page, or a line "Docs: <reason>" in a commit message, answers for its own
    commit and those before it, so code added afterwards needs its own.
    """
    if not git("rev-parse", "--verify", "--quiet", "origin/main"):
        return
    code: list[str] = []
    answers: list[str] = []
    for commit in git("rev-list", "--no-merges", "origin/main..HEAD").split():
        files = git("diff-tree", "--root", "--no-commit-id", "--name-only", "-r", commit).splitlines()
        # A translation changes no behavior.
        if any(f.startswith(("native/src/", "control/")) and not f.startswith("control/po/") for f in files):
            code.append(commit)
        if any(f == "README.md" or (f.startswith("docs/") and f.endswith(".md")) for f in files) or re.search(
            r"^Docs: \S", git("log", "-1", "--format=%B", commit), re.MULTILINE
        ):
            answers.append(commit)
    for commit in code:
        if any(
            subprocess.run(["git", "merge-base", "--is-ancestor", commit, answer], cwd=ROOT).returncode == 0
            for answer in answers
        ):
            continue
        errors.append(
            f"{git('log', '-1', '--format=%h %s', commit)}: changes the program and no page. "
            'Change its page, or say why none needs it with a line "Docs: <reason>"'
        )


check_required_documents()
check_index_coverage()
check_named_interface()
check_pages_follow_code()
check_archive_authority()
check_word_budgets()
check_retired_vocabulary()
check_retired_sizing_name()

if errors:
    for error in errors:
        print(f"documentation guard: {error}", file=sys.stderr)
    raise SystemExit(1)

print("Documentation hygiene checks passed.")
