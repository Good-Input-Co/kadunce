# Working on Kadunce

Kadunce is a KWin effect that shows windows as cards. These are the rules for
anyone who changes this repository, person or assistant.

## Before you start

1. Read this page.
2. Run `git fetch --all`, then `git branch -r --no-merged origin/main`.
   Unfinished work is kept on branches, never on `main`. Read any newer branch
   on your subject before you plan. Before you merge one, compare it with what
   `main` holds now, not with where it started.
3. Open only the pages and code your change needs. `docs/README.md` lists every
   page.
4. Always read these first:

| If you change | Read |
| --- | --- |
| How windows move, who holds them, layouts, or going between cards | `docs/CARD-LIFECYCLE.md` |
| Any gesture or key | `docs/INPUT.md` |
| Anything people see | `docs/ITASCA-VISUAL-LANGUAGE.md` |

If you have the private Shuffle checkout beside this one, also read
`../shuffle/docs/suite/CURRENT_STATE.md` for what works today and
`../shuffle/docs/suite/SWARM.md` for work in hand. The order of work is on the
board linked from `../shuffle/AGENTS.md`. The `README.md` in that folder says
how to write there. Without that checkout, say that the plan wasn't available.
Don't invent an order.

## Rules for every Good Input repository

- Get the maintainer's agreement on behavior and looks before you build. Open an
  issue with your evidence, limits and alternatives, and a picture of anything
  people see.
- Change only what was asked for. Report anything else you find.
- One person or assistant changes the code in a repository at a time. Anyone
  else only reviews, or works on different files.
- Reproduce a bug before you fix it, and measure what causes it. If you can't
  make it happen, you can't show that it's fixed.
- Never depend on Shuffle's private features.

## Handing out and testing work

- Keep a task short. Give the repository, the result you need, the pages that
  matter, the checks, when to stop, and what is allowed. Leave out history.
- If someone else has to act, write one note in the private record's `SWARM.md`,
  and delete it when it's done.
- Put two or three related checks by hand into one build. What passed stays
  unchanged, and the next build fixes only what failed.
- Keep a study, a small prototype and the full work apart. Unfinished structural
  work stays on a named WIP branch.
- Nothing merges until the maintainer has accepted it on their own PC, even when
  every test passes. If it can't be seen there, say so, say how you tried it, and
  wait for a yes.

## Safety

- The Cards switch in the tray must always work, also when the effect is off or
  won't load. Never remove it or make it optional.
- If the switch's check fails, don't release, whatever the other tests say.
- If a test can't reach D-Bus or the display, fix the test setup. It doesn't
  mean the switch is broken (`docs/TESTING.md` § Failure classification).
- Keep private test sessions and your real session apart. Never test on the live
  session: outside a private compositor, don't start `plasmashell`, script
  panels, or kill a process by `$PPID`. This once froze a whole computer.

## Checks

Run `tests/verify.sh` before you call a change finished, and read its own exit
status, not a pipe's. `docs/TESTING.md` says what each other check proves and
when a build can be released.

## Versions

Repairs, polish and regression fixes raise the patch number. A new feature
raises the minor number.

## Writing

- Say a rule once, on the page for its subject, and link to it elsewhere.
  Replace old text. Never add a correction beside it.
- A change to what Kadunce does changes its page in the same pull request.
  `tests/verify-docs.py` refuses one that doesn't (`docs/TESTING.md` § Keeping
  the pages true).
- Every gesture and key is defined in `docs/INPUT.md`, which opens with the
  controls map. README rows repeat the map's. `tests/verify-public.py` checks
  the map.
- This repository is public. Describe the software as it is now: Kadunce does
  things, and you act. No names, approvals, dates of approval, chat or handover
  notes. `tests/verify-public.py` checks files and commits that aren't pushed
  yet.
- Plans, status, what the work taught us and notes between contributors are kept
  privately. `docs/LIMITATIONS.md` says what Kadunce doesn't do yet.
- Put a lasting decision in `docs/DECISIONS.md`: the rule, why, and what was
  turned down.
- How something was found, measured and accepted goes in the commit message.
  Pages carry no progress reports, build hashes or test logs. Removed text stays
  in Git history.
- Code comments explain what the code does and why, and nothing else.
- Use the words in `docs/TERMINOLOGY.md`. Its § Enforcement names two old ones
  that must stay for now.
- Add a new page to `docs/README.md` in the same change, or
  `tests/verify-docs.py` fails. It also checks the word limits (`docs/README.md`
  § Keeping documentation small).

## Git history

- Commits carry no AI assistant as author or committer, and no credit lines for
  one. The `Commit credit` check enforces it.
- Work freely on your own branch, and commit as you go.
- Before you open or merge a pull request, clean up the branch. Its history
  should show product or engineering changes, not your debugging.
- Keep commits that stand for separate behavior, architecture, migration or
  design decisions. Squash failed attempts, test repairs, typo fixes, CI retries
  and forgotten files into the commit they belong to.
- Aim for one to three meaningful commits per pull request. Don't combine
  unrelated changes to get there.
- Clean up the branch before anyone installs or tests it, so that what they test
  is what gets merged. Don't rewrite it after that.
- Never rewrite history that is already on `main` or `next`.

## Installation handover

- With the permission of the person whose session it is, an assistant on that
  computer may run `./install.sh`. Restarting the session and signing out wait
  for that person's go. No task changes that.
- Otherwise, hand the tested build over as one command to copy and paste. The
  private record's `HANDOVER.md` says what to include.
- After installing, run `bash tests/verify-live-control.sh` in the graphical
  session. It checks that the tray switch is there and active. It doesn't check
  that the switch starts with the session.
- Don't switch the live effect or publish unless the task says so in words.
