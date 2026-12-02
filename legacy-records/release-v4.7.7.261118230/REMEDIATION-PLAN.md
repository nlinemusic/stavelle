# Stable Jubelle: remediation plan for the 19 Nov 2026 pre-release `v4.7.7.261118230`

Prepared on 1 Dec 2026 (America/Chicago). This plan belongs to the **legacy Stable Jubelle** (GPL, MuseScore-based) and is kept separate from Jubelle Next.

**Status:**
- Steps 1–3 done (evidence gathered).
- Step 4 prepared in source: branch `jubelle/stable-fdkfree-4.7.7`. It is **not built**, because starting the CI builds was refused to this session and needs the owner.
- Steps 5–6 have **not** been carried out. They change public assets or publish releases, and the owner must approve them first.

Nothing here is a legal conclusion. No public statement has been made that the past distribution was or wasn't compliant.

## 1. Preserve the original release (done)
- **Untouched on GitHub:** the release page, the four assets, the tag `v4.7.7.261118230` → `207614e5`, and the branch `checkpoint/stable-4.7.7.261118230`. Nothing was deleted or replaced, and no history was rewritten.
- **Copies:** the MSI and DMG were downloaded on 1 Dec and both match the published `SHA256SUMS`:
  - MSI `f0172a2f…2b16b`;
  - DMG `884c8dfc…24800`.
- **Records on the branch `legacy/records-2026-12-01` (this folder):** release metadata with download counts (MSI 5, DMG 1 on 1 Dec), `SHA256SUMS` and `.sig`, and the full logs of the build runs (`44417070035` Windows, `44417075277` macOS) and the publish run (`44425512989`).

## 2. What was distributed (evidence)
| Evidence | Finding |
|---|---|
| Source at tag | FDK AAC 2.0.3 vendored; compiled and statically linked into the audio engine when audio export is enabled (the app default) |
| Windows build log (run 44417070035, the build the publish run took its MSI from) | `Linking C static library …\fdk_aac\fdk-aac-2.0.3\fdk-aac.lib`, then `Linking CXX executable Jubelle.exe`, then the MSI generated |
| **MSI contents** (read-only inspection run `46778546131` on branch `legacy/msi-inspection-2026-12-01`: administrative extraction, 2,391 files; log in `msi-inspection/`) | `Jubelle\bin\Jubelle.exe` contains the FDK AAC library strings "FDK Tools" and "AAC Encoder", so **the FDK encoder is compiled into the executable**. Licence-like files present: `bin\ffmpeg\LICENSE.txt`, `bin\ffmpeg\NOTICE.txt`, `sound\MS Basic_License.md`. **No Fraunhofer FDK licence notice** among the installed files. (The word "Fraunhofer" also occurs once each in `Qt6Gui.dll` and FFmpeg's `avcodec-62.dll`; those are other components' own strings, not an FDK notice.) |
| **DMG contents** (decompressed and searched, 1 Dec) | FDK strings present (`aacEncOpen` ×2, "FDK Tools", "AAC Encoder", 302 × `FDK_`); "Fraunhofer" absent, so no FDK notice |
| The installer's licence screen | GPL text only (earlier finding, `docs/08` on the legacy branch) |

## 2a. Additional findings (1 Dec 2026, later)
- **Release candidate 1 (`v4.7.7.261118172`, tag → `9234529d`).** According to the owner's project document "Release Candidate 1 Results (18 Nov 2026)", it was published on 18 Nov as a signed Testing pre-release (release-workflow run 44365194815, with an MSI from Windows build 44358346936 and a DMG from macOS build 44347508210). Its source also contains FDK AAC 2.0.3 (`src/framework/audio/thirdparty/fdk-aac` exists at `9234529d`).
  - **The GitHub release for that tag no longer exists:** the API returns 404 and only `v4.7.7.261118230` is listed. The tag itself remains.
  - When and why the release was removed is not recorded in the documents read. Its download counts are unknown.
  - RC1 is therefore part of the same issue. It is listed for the owner's and counsel's review (LR-13).
- **The download counts include our own inspection downloads.** On 1 Dec the counts were MSI 7, DMG 2 (`SHA256SUMS` 5, `.sig` 3). At least 2 MSI downloads (this session's copy and the read-only CI inspection) and 1 DMG download were made for this investigation. So third-party downloads are at most MSI 5 and DMG 1, and possibly fewer: the 1 Dec preservation snapshot may already have included the session's first download.
- **Fact:** the published Windows and macOS installers contain the Fraunhofer FDK AAC encoder, statically linked into a GPL-3.0 program, without the FDK licence text.
- **Concerns, for review by a lawyer and not concluded here:**
  - (a) the FDK licence requires its notice with binary distributions, and it was missing;
  - (b) the FSF and Debian regard the FDK licence as incompatible with the GPL; Fedora accepts only a patent-stripped variant;
  - (c) the FDK licence grants no patent licence for AAC.
- **Unknown:** whether any further obligation arises from past distribution: 6 downloads, a public repository, a personal testing release.
- **Do not assume** that removing FDK from future builds settles everything about past ones. That is open question LR-13 in the Jubelle Next legal-risk register.

## 4. A corrected build (prepared in source; not built)
- The FDK removal already exists: commit `6de6c00d` (18 Nov, on `engine/next`) replaces FDK with FFmpeg's native AAC encoder (LGPL, dynamically linked, already bundled for video).
  - Its Windows and macOS CI runs (44447159173, 44447162973) passed the AAC and MP4 export checks: AAC-LC, 2 channels, 44.1, 48 and 96 kHz, valid ADTS frames, correct length.
- **Proposed source for the corrected release** (needs approval): a new branch `release/4.7.7-fdkfree` from `207614e5`, containing:
  - a cherry-pick of `6de6c00d` only (the app source changes of that commit and nothing from the engine work);
  - a `THIRD-PARTY-NOTICES` file (FFmpeg LGPL notice and source offer, fonts, SoundFont, every bundled library), shipped in both installers and linked from About.
- **Tests before release (affected audio-export features):**
  - WAV, FLAC, MP3, OGG and AAC at every offered rate and depth, with automatic header checks;
  - MP4 video with sound, compared WAV-against-MP4;
  - drum-stem export;
  - the app check, the UI self-test, and the coexistence test;
  - a binary scan of the new MSI and DMG confirming **no** FDK strings;
  - the owner's hands-on check.

## 5. Release as a **new version** (not done; needs approval)
- Publish, for example, **4.7.7.2612xx** as a new pre-release, signed with the owner's update key as before.
- **Do not overwrite or delete the 19 Nov assets.** Options for the old release:
  - **(a)** leave it unchanged and point to the new version in the new release's notes;
  - **(b)** edit only the 19 Nov release's description to say a corrected build is available. A factual note with no legal claims, e.g.: "A corrected build, 4.7.7.2612xx, removes a third-party AAC encoder component and adds complete third-party notices. Please use it instead."
- The updater (Testing channel) offers the new version to installed copies.

## 6. Record of changes
Every step above, and its date and run IDs, is added to this file as it happens.

- **1 Dec 2026:**
  - Release assets downloaded and verified.
  - Build and publish logs preserved.
  - MSI inspected by read-only run `46778546131`.
  - Corrected source prepared on branch `jubelle/stable-fdkfree-4.7.7` (from `207614e5`):
    - `313ff21f`: the media-module file move that the FDK removal depends on;
    - `8a02ad1f`: a cherry-pick of `6de6c00d`, without its engine documentation file;
    - `a1436101`: `THIRD-PARTY-NOTICES.txt`, generated from the source tree's licence files and installed with the app.
  - The pushed commits carry `[skip ci]`, so no build ran. A request from this session to start the Windows and macOS testing builds was refused by the session's safety controls. **The owner (or a session they authorise) starts them:** the Build: Windows and Build: macOS workflows, on `jubelle/stable-fdkfree-4.7.7`, build mode `testing`.
  - **Not yet done:** an About-box link to the notices file; the full test list in step 4; the new version number; the release.

## Decisions needed from the owner
1. Approve building the corrected release from `207614e5` + `6de6c00d` + notices (step 4).
2. Choose the handling of the old release: (a) leave it unchanged, or (b) add a factual pointer note (step 5).
3. Whether to seek legal advice on past distribution before or after publishing the corrected build (LR-13).
