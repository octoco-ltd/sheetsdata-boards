# Handoff: PR #5 (results without the solver, open-source files)

Remove this file before merging PR #5 (or drop it in the history rewrite). Branch:
`claude/dispatch-20261228-remove-solver-u5k3au`. Never rebase or force-push it. Every commit ends with the trailer
`Dispatch-Job: 20261228-remove-solver-source-from-public-c586`. Use `gh api` (REST) only: `gh pr` and `gh issue` fail here.

## Done (all pushed)

- 11 solver files removed (see the history plan below). The results stay and fall under the root `LICENSE.txt`.
- The six results READMEs (four `current/README.md`, `fan-controller/heat/README.md`, the root README) say only what
  the results show, with no solver internals. Two review rounds ran on the fix round, and every finding is applied.
- "Not measured" captions removed: the five results READMEs, and `fan-controller/case/case.py` and `HOWTO.txt` (commit
  c97aa27, not reviewed yet). `co2-light/hardware/calc/chamber.py` keeps "typical values, not measured": it describes
  an input. The site's own captions are in the sheetsdata repo, which this job may not change:
  `web/src/lib/board-current/{boards.ts:93,115, controls.ts:47, fern.ts:39, heat.ts:19}`, `web/src/lib/home-facts.ts:199`,
  tests in `web/src/__tests__/components/{current-cycle,current-steps,heat-view}.test.tsx`, and the `studio/` READMEs.
- Open-source files: README per board, CONTRIBUTING.md, SECURITY.md, CODE_OF_CONDUCT.md (Contributor Covenant 2.1,
  reports to support@sheetsdata.com, SheetsData's public support address), `.github` issue forms and PR template,
  `.gitignore` grouped by tool (no tracked file newly ignored), and the root README rewritten.
- Hardware notes: no distributor named as a source. The datasheets are cited without order codes, and the stock data
  and three distributor-hosted links are gone. The MCP6561 row links Microchip's DS20002139E, with pp 1, 3, 15, 19 and
  31 checked.
- The CSV kept its CRLF endings (32794d7).

## Left

1. Apply the open findings of the fresh-context review of 3495a70..4a507b3 (verdict "changes"). The facts behind each
   fix are already checked:
   - blocking `fan-controller/hardware/DESIGN.md:78/92`: "p62 row 163" no longer names a document. Change line 78 to
     "Pages refer to the stated edition, or else to the maker's document for the part, as read with SheetsData." (The
     CO2 notes already use "read through SheetsData".) In the C4–6 row write "CL21 is the 0805 size (Samsung MLCC
     catalogue, November 2015, p4)". Checked: that catalogue (84 pp) has "21 = 0805(2012)" on p4. It does NOT list
     CL21B104KCFNNN, only the automotive CL21B104KCFWPN/KCCWPN on p66–67. So the document behind "p62 row 163" is a
     different one that can't be fetched here.
   - suggestion `DESIGN.md`: the L1, C1–3, D5–6, J1–3, RT1 and R1–8 rows have no edition; the new line 78 covers them.
     Commit 0feece7's message overstates "by maker and edition"; say so in the fix commit's message.
   - suggestion `README.md:16`: write "the KiCad 10 project with its own libraries, a parts list, and notes with the
     datasheet page behind each value. Gander, Fern and the fan controller also have the Gerbers and the placement file."
   - suggestion: the CO2 light's KiCad `Datasheet` fields link 5 datasheets on distributor hosts (dial.kicad_sch,
     power.kicad_sch, radio.kicad_sch, lib/air-dial.kicad_sym, both .kicad_pcb). Put this under "Needs owner decision".
   - nit `DESIGN.md:97`: write "p2 F is ±1%". The UNI-ROYAL chip-series copy (9 pp) has F=±1% in §2.3 on p2, and its
     p4 matches the row (0805 2.00 × 1.25, 1/8 W).
   - nit `DESIGN.md:124`: write "SheetsData's BOM check flags RT1 as NRND …" (that was the original source).
   - nit: the F1, J1–3 and D5 links stay unlinked. The Littelfuse PDF can't be checked from here: littelfuse.com has an
     expired certificate, www answers scripts with 403, and a browser fetch was refused. Don't retry that.
   - nit `CONTRIBUTING.md:8`: "The forms ask for the board, and the mistake form for the folder too."
   - nit `CONTRIBUTING.md:18`: "The CO2 light's README says how; for Fern and Gander, `build-report.txt` lists the
     commands." (Gander's BENCH.md covers commissioning a built board.)
   - nit `fern/README.md:26`, `gander/README.md:27`: "as the hardware/ and case/ LICENSE.txt say" (their MIT firmware
     licences don't mention KiCad).
   - nit `SECURITY.md:13`: add "Problems in RadioLib, which Gander's firmware bundles, go to RadioLib (its SECURITY.md)."
2. Run review round 2 (the last one) on the fixes plus c97aa27, 32794d7 and this file's removal. List anything still
   open in the agent report.
3. Push. Retitle the PR `Every board: the results without the solver, and the open-source basics`. Rewrite its body
   (Summary, Changes, Testing, Risks/notes with "Material: licence change, removal of a published program",
   "Needs owner decision": the reporting address and GitHub's private vulnerability reporting (off), Fern's and
   Gander's hardware licences naming the firmware while their firmware/ folders are MIT, no terms for incoming
   contributions, the KiCad Datasheet fields). End it with `<!-- Dispatch-Job: 20261228-remove-solver-source-from-public-c586 -->`.
4. Post the history plan below as a PR comment, then one plain comment with the head SHA. Update the agent-report
   comment (id 8147629301) in place: fix_rounds 1, all review rounds, ci "none", needs_heinrich true.

## History-rewrite plan (to post; nothing rewritten yet)

Goal: no commit keeps the solver source or its licences, and the history becomes short conventional commits by one
author. The final tree stays exactly `main` after #4 and #5 are merged.

Scrub from every commit (the only solver files on any branch, checked with `git log --all --name-only`):

```
co2-light/current/current.cpp
co2-light/current/lights.c
co2-light/current/LICENSE.txt
fan-controller/current/current.cpp
fan-controller/current/LICENSE.txt
fern/current/current.cpp
fern/current/LICENSE.txt
gander/current/return.py
gander/current/LICENSE.txt
fan-controller/heat/heat.py
fan-controller/heat/LICENSE.txt
```

Before: main has cbcd564, 9bf0329, 18472a7, 5bd407f, 88c9a99, a3d460c, 5703b3a, 552762e, 8eba217 (merge #1), 83bc6b8,
4c28c3b (merge #2), 92d0169, 6947f6a (merge #3). Plus #4 (d913162, e8c1115) and #5. The solver paths were touched by
a3d460c, 552762e, 83bc6b8, 92d0169 and 7847400.

After (oldest first):

| # | Message | From |
|---|---|---|
| 1 | `feat: add four boards designed by AI` | cbcd564 |
| 2 | `feat(gander): add firmware 1.0` | 9bf0329 |
| 3 | `fix(fern): bring back readings and the button after a sudden restart` | 18472a7 |
| 4 | `docs: update the board pictures` | 5bd407f, 88c9a99, 5703b3a |
| 5 | `docs: publish the current and heat results` | a3d460c, 552762e, 83bc6b8, 92d0169 (scrubbed), 7847400, ea2b0ef, 959e3f0, 173d9de, 2dfdee9, 3495a70, c97aa27 |
| 6 | `feat: add the SheetsData logo to every board and case` | d913162, e8c1115 (#4) |
| 7 | `docs(hardware): cite the makers' documents, not distributor data` | 0feece7, 32794d7, later note fixes |
| 8 | `chore: group .gitignore by tool` | e16290f |
| 9 | `docs: add contributing, security and conduct files, and issue forms` | 9b3512e, later fixes |
| 10 | `docs: add a README to each board and describe every folder` | 3f06d75, 4a507b3, later fixes |

Drop the merges, the empty a423ad8 and this file. Squashing row 5 leaves no commit with the old READMEs that described
how to run the solver. Author and committer: `SheetsData <support@sheetsdata.com>`; today there are four author
identities plus GitHub web merges. The new messages drop every old trailer. Each commit keeps its first author date.

Steps:
1. Merge #4 and #5: checked, they merge cleanly in either order (`git merge-tree`). Pause other work.
2. Backup off GitHub: `git clone --mirror https://github.com/octoco-ltd/sheetsdata-boards.git boards-backup.git`.
3. Fresh clone: `OLD=$(git rev-parse origin/main)`, then
   `git filter-repo --invert-paths --paths-from-file scrub-paths.txt --name-callback 'return b"SheetsData"' --email-callback 'return b"support@sheetsdata.com"'`.
4. `git rebase -i --root --committer-date-is-author-date` in the order above: `pick` the first commit of each row,
   `fixup` the rest, `exec git commit --amend -m "<message>"` after each row (set `GIT_COMMITTER_DATE`). Rows 4 and 5
   share no files (checked), so moving row 4 first can't conflict.
5. Check that `git diff $OLD HEAD` is empty, `git log --all -- $(cat scrub-paths.txt)` prints nothing,
   `git log --format='%an <%ae>|%cn <%ce>' | sort -u` prints one line, and `git log --oneline` matches the table.
6. Lift the force-push protection on main for this one push: `git push --force-with-lease=main:$OLD origin main`. Delete
   `co2-light-current`, `fan-controller-heat`, `fern-gander`, `claude/sheetsdata-logo` and #5's branch, then restore
   the protection.
7. GitHub keeps the old commits through PRs #1–#5 and its caches: ask GitHub Support to remove them.
8. Everyone re-clones. Copies made earlier, such as clones and archives, keep the old history.

## Gotchas

- Python's text mode (`open()`, `subprocess(..., text=True)`) turns CRLF into LF without saying so. The parts CSV is
  CRLF. Check line endings with raw bytes: `git cat-file blob <rev>:<path> | grep -c $'\r$'`.
- The link checker reads `git ls-files`, so stage new files first, and skip `gander/firmware/components/`. Six failures
  are expected: four Home Assistant anchors added by script, microchip.com's 403, and `github.com/mozilla/diversity`.
  Only this repo is reachable on GitHub from here.
- Reviewer subagents run in the background. Don't end the turn while one runs.
- PR text and comments stay neutral: no job ids, session links or quotes, and no wording that suggests an incident.
