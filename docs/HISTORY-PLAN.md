# Proposed history rewrite

This plan is for owner review. It would remove the solver source and its licences
from public Git history and consolidate the surviving history into ten commits.
The final tree must match the tree on `main` after PRs #4 and #5 land, including the
results, firmware, root licence, CO2 light design calculations and this plan.

## Before

At the PR #5 handoff, `main` contained 13 commits, including the merges for
PRs #1–#3. PR #4 adds `d913162` and `e8c1115`. PR #5 continues from `e8c1115`
and deletes the solver files from its tip. The following paths still occur in
earlier commit snapshots.

| Paths to scrub | First present | Other commits that still contain the paths |
| --- | --- | --- |
| `fan-controller/current/current.cpp`, `fan-controller/current/LICENSE.txt` | `a3d460c` | `5703b3a`, `552762e`, `8eba217`, `83bc6b8`, `4c28c3b`, `92d0169`, `6947f6a`, `d913162`, `e8c1115`, `a423ad8` |
| `co2-light/current/current.cpp`, `co2-light/current/lights.c`, `co2-light/current/LICENSE.txt` | `552762e` | `8eba217`, `83bc6b8`, `4c28c3b`, `92d0169`, `6947f6a`, `d913162`, `e8c1115`, `a423ad8` |
| `fan-controller/heat/heat.py`, `fan-controller/heat/LICENSE.txt` | `83bc6b8` | `4c28c3b`, `92d0169`, `6947f6a`, `d913162`, `e8c1115`, `a423ad8` |
| `fern/current/current.cpp`, `fern/current/LICENSE.txt`, `gander/current/return.py`, `gander/current/LICENSE.txt` | `92d0169` | `6947f6a`, `d913162`, `e8c1115`, `a423ad8` |

`7847400` deletes all eleven paths. The solver source changes in `a3d460c`,
`552762e`, `83bc6b8` and `92d0169`. The three older topic branches and the
PR #4 branch still point to snapshots with those paths.

## After

| Order | Commit | Source changes |
| --- | --- | --- |
| 1 | `feat: add four boards designed by AI` | `cbcd564` |
| 2 | `feat(gander): add firmware 1.0` | `9bf0329` |
| 3 | `fix(fern): bring back readings and the button after a sudden restart` | `18472a7` |
| 4 | `docs: update the board pictures` | `5bd407f`, `88c9a99`, `5703b3a` |
| 5 | `docs: publish the current and heat results` | `a3d460c`, `552762e`, `83bc6b8`, `92d0169`, `7847400`, `ea2b0ef`, `959e3f0`, `173d9de`, `2dfdee9`, `3495a70`, and the results README changes from `c97aa27` |
| 6 | `feat: add the SheetsData logo to every board and case` | `d913162`, `e8c1115`, and the fan controller case notes from `c97aa27` |
| 7 | `docs(hardware): clarify manufacturer references` | `0feece7`, `32794d7`, and the hardware notes fix from `0b132ef` |
| 8 | `chore: group .gitignore by tool` | `e16290f` |
| 9 | `docs: add contributing, security and conduct files, and issue forms` | `9b3512e`, and the contributing and security fixes from `0b132ef` |
| 10 | `docs: document each board and the history proposal` | `3f06d75`, `4a507b3`, the README fixes from `0b132ef`, and this plan |

Drop the merge commits, the empty `a423ad8`, and the interim handoff note.
Keep the final results READMEs in commit 5 so their earlier instructions for
running the solver disappear. Apply the case notes in commit 6 after the logo
changes to the same case files. Use `SheetsData <support@sheetsdata.com>` as
author and committer, keep the first source commit's date for each group, and
omit the old commit trailers.

### Expected size

The eleven paths account for seven unique blobs totaling 299,459 bytes
(292.4 KiB) before compression. Those blobs occupy 57,413 bytes (56.1 KiB)
in the existing pack. That puts the source-only estimate at about 21.52 MiB
before and 21.47 MiB after, a reduction of about 0.25%. This calculation uses
the pack in the takeover clone at the handoff. Repacking, rewritten commit
and tree objects, and the treatment of old refs will affect the actual size.

## Procedure after owner approval

1. Land PRs #4 and #5, pause other work, and save an off-GitHub mirror of all
   refs. Record the final `main` commit and tree IDs from that mirror.
2. In a separate disposable clone, use `git filter-repo` with an inverted path
   list containing the eleven paths and `docs/HANDOFF.md`. Keep the mirror
   untouched. Use the filter's commit map to identify the scrubbed source
   commits for the ten groups above.
3. Assemble the ten groups into a linear branch in the disposable clone.
   Apply only the indicated file changes for split commits. Before publishing,
   require the final tree ID to match the recorded tree ID exactly. Check the
   commit log for the ten messages and a single author and committer identity.
   Check every commit reachable from the refs proposed for publication for the
   scrubbed paths and former solver blobs. Measure the final pack in a clean
   clone containing those refs.
4. Publish only after the owner approves the verified result. With a repository
   administrator, arrange a one-time force push using a lease against the
   recorded `main` commit. Remove the obsolete branches
   (`co2-light-current`, `fan-controller-heat`, `fern-gander`,
   `claude/sheetsdata-logo` and the PR #5 branch), and restore branch
   protection. Recheck the advertised branches and tags from a fresh clone.
5. Ask GitHub Support to remove old pull request refs and cached views for
   PRs #1–#5. Tell contributors to re-clone. Copies made before publication,
   such as existing clones and archives, can still retain the old history.
