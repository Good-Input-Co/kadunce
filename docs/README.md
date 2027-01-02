# Documentation

Each page covers one subject and says what is true now. If two pages disagree,
the one listed for the subject wins.

## Routing

Find the page for your subject:

### Using Kadunce

| Page | What it covers |
| --- | --- |
| `../README.md` | What Kadunce is and how to install it |
| `INPUT.md` | Every gesture and key |
| `LIMITATIONS.md` | What it doesn't do yet, and what it won't do |
| `TERMINOLOGY.md` | What its words mean, and how to use them |

### Changing Kadunce

| Page | What it covers |
| --- | --- |
| `../AGENTS.md` | The rules for changing this repository, for people and assistants |
| `../CLAUDE.md` | Where Claude Code starts. It points to `AGENTS.md`. |
| `ARCHITECTURE.md` | How the code is built, how windows move between its parts, and safety |
| `CARD-LIFECYCLE.md` | What happens to a window from becoming a card until Kadunce gives it back |
| `TABLE.md` | Table: workspaces, how it looks, and its rules |
| `ITASCA-VISUAL-LANGUAGE.md` | The design style Kadunce shares with its sister projects, and Kadunce's sizes |
| `DECISIONS.md` | Why it works this way, and what we turned down |
| `TESTING.md` | How to run each check, what it proves, and what a failure means |

### Connecting to Kadunce

| Page | What it covers |
| --- | --- |
| `TETTEGOUCHE-CONTEXT.md` | Kadunce's D-Bus interface: reading its state, guests, claims, menus and notes |
| `REQUESTS.md` | Calls that open apps at a place, bring them back, arrange saved layouts and hold a window beside the cards |

### The project

| Page | What it covers |
| --- | --- |
| `TRADEMARKS.md` | The names and marks, which the code license doesn't cover |
| `UPSTREAM.md` | Problems in KDE's software that we could report or fix |

## Keeping documentation small

`tests/verify-docs.py` sets a word limit for the largest pages and for all of
them together. `../tests/verify.sh` runs it. When a page is over its limit, cut
it. Removed text stays in Git history. Only a maintainer may agree to raise a
limit.
