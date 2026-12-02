# Legacy records (preserved 1 Dec 2026)

This branch (`legacy/records-2026-12-01`) records the state of the Stavelle / Jubelle legacy work at the clean-room transition. **Nothing here may be used by Jubelle Next.** All code referenced here is GPL-3.0 and derived from MuseScore Studio.

No branch, tag, release, release asset or commit was deleted or rewritten.

## 1. `engine/next` is frozen

| Item | Value |
|---|---|
| Frozen head | `1a837389c83218461f09fed4537672ed91a41eb5` ("Engine S7: augmentation dots") |
| Freeze marker (branch, remote) | `legacy/engine-next-frozen-2026-12-01` → `1a837389` |
| Freeze marker (annotated tag, local only) | `legacy/engine-next-frozen-2026-12-01`. The session's proxy refused to push tags, so the branch above is the durable marker. |
| Rule | No further commits, cherry-picks or merges from `engine/next` into Jubelle Next. Classification: Phase 1 Clean-Room Audit (1 Dec 2026). |

## 2. Uncommitted work, preserved (not discarded)

| Item | Where |
|---|---|
| The working tree as of 1 Dec 2026, about 18:15 CST (5 modified tracked files and 4 untracked files: `layout/accidentals.*`, `layout/shape.*`) | commit `32384bda` on branch `legacy/engine-next-wip-2026-12-01`. It was built from a separate index, so the working tree itself was left exactly as it was. |
| The same, as files | `working-tree/engine-next-working-tree-tracked.diff`, `working-tree/engine-next-wip-commit.patch`, `working-tree/working-tree-status.txt` |
| An older stash (`stash@{0}`, 25 Nov 2026, "WIP on engine/next: 4eda6156"; 7 files, +350/−13) | commit `7fd3e109` on branch `legacy/stash-2026-11-25`; also `working-tree/stash-2026-11-25.diff` |
| Every ref and its commit at preservation time | `working-tree/all-refs.txt` |
| A full `git bundle` of all refs (154 MB) and these files | kept in the session workspace (`/home/claude/legacy-preservation-2026-12-01`). The bundle is not committed; its content is already on the remote. |

The local branch `release-merge` (`761b29bb`) was never pushed. It is already an ancestor of `main`, so its content is preserved.

## 3. The 19 Nov 2026 release `v4.7.7.261118230`

| Item | Value |
|---|---|
| Release metadata at preservation time | `release-v4.7.7.261118230/release.json` (GitHub API, including download counts) |
| Checksums and signature (as published) | `release-v4.7.7.261118230/SHA256SUMS`, `SHA256SUMS.sig` |
| Installer copies | downloaded on 1 Dec 2026, verified against `SHA256SUMS` (both OK), and kept in the session workspace. The published assets on GitHub are untouched and remain the primary record. |
| Build chain | Windows build run `44417070035` and macOS build run `44417075277` (commit `d8700c11`, branch `jubelle/phase-3`) produced the installers. Publish run `44425512989` (tag `207614e5`) downloaded those runs' artifacts and published them. Between `d8700c11` and `207614e5` only a test tool and the release notes changed. Run metadata, artifact lists and full logs are in `release-v4.7.7.261118230/ci/`. |
| FDK AAC: evidence | Windows build log (`run-44417070035`): `Linking C static library src\framework\audio\engine\fdk_aac\fdk-aac-2.0.3\fdk-aac.lib` at 23:08:31, then `Linking CXX executable Jubelle.exe`, then CPack `Jubelle-4.7.7.msi generated`. macOS DMG, decompressed and searched on 1 Dec 2026: FDK strings present (`aacEncOpen`, `FDK Tools`, `AAC Encoder`, 302 × `FDK_`); the word "Fraunhofer" absent. |

The remediation plan is kept separately: "Jubelle Stable - Nov 19 Release Remediation Plan" in the claude.ai project.
