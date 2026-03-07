# Phase 7 of 8 — Testing Matrix
## All test scenarios from requirements §12, plus regression cases

---

## How to Use This Document

Each test case has:
- **ID** — reference in bug reports
- **Precondition** — system state before running
- **Steps** — what to do
- **Expected** — what should happen
- **Pass Criteria** — specific, verifiable outcome

Run tests in a **Windows 10/11 VM** that can be snapshotted and restored between test runs.

---

## Group 1: Fresh Installation

| ID | Precondition | Steps | Expected | Pass Criteria |
|----|---|---|---|---|
| T-FRESH-01 | Clean Windows 10 VM, DCS World installed, no Disco | Run installer, accept all defaults, click Install | Installs successfully | App in `C:\Program Files\Disco Flight Assistant`, appears in Settings → Apps |
| T-FRESH-02 | Clean Windows 11 VM, DCS OpenBeta only | Run installer, defaults | Detects OpenBeta, integrates | Export.lua in DCS.openbeta\Scripts modified with Disco section |
| T-FRESH-03 | Clean VM, no DCS installed | Run installer | Warns DCS not found, offers skip | Warning shown on DCSConfigPage; user can proceed without DCS integration |
| T-FRESH-04 | Clean VM, standard user (no admin) | Double-click installer | UAC elevation prompt shown | After elevation, installer continues normally |
| T-FRESH-05 | Clean VM, admin, only 100 MB free on C: | Run installer | Insufficient disk space error | Clear error on InstallDirPage; Next disabled |
| T-FRESH-06 | Clean VM, DCS installed, choose custom path with spaces | Install to `C:\My Apps\Disco Flight` | Installs correctly | Paths with spaces work in Export.lua, shortcuts, and registry |
| T-FRESH-07 | Clean VM, DCS with existing export.lua (SRS only) | Run installer | Appends Disco after SRS; SRS preserved | SRS entry intact; Disco section added; both sections present |
| T-FRESH-08 | Clean VM, DCS with existing export.lua (TrackIR + SRS) | Run installer | Appends Disco; preserves both existing entries | All three sections present in export.lua |

---

## Group 2: Upgrade / Reinstall

| ID | Precondition | Steps | Expected | Pass Criteria |
|----|---|---|---|---|
| T-UPG-01 | v0.9 installed, all defaults | Run v1.0 installer | Upgrade mode detected, in-place upgrade | Welcome page shows upgrade notice; existing config preserved; version updated in registry |
| T-UPG-02 | v0.9 installed, custom config files modified | Run v1.0 installer | User's config not overwritten | Custom values in config files survive upgrade |
| T-UPG-03 | v0.9 installed, DCS integration present | Run v1.0 installer | Old Disco export.lua entry replaced with v1.0 entry | Only one Disco section in export.lua; version comment updated |
| T-UPG-04 | v0.9 installed, user manually edited export.lua Disco section | Run v1.0 installer | Old entry replaced; user warned | No duplicate sections; clean replacement |
| T-UPG-05 | Partial/corrupted previous install (exe missing, registry intact) | Run installer | Detects orphaned registry; proceeds as clean install | Installer handles missing files gracefully; no crash |

---

## Group 3: Uninstall from Settings → Apps

| ID | Precondition | Steps | Expected | Pass Criteria |
|----|---|---|---|---|
| T-UNINST-01 | Disco installed, DCS integration active | Settings → Apps → Disco → Uninstall → Complete | Everything removed | No files in install dir; no registry keys; no Disco entry in export.lua; not in Settings → Apps |
| T-UNINST-02 | Disco installed | Uninstall → Keep Settings | App files removed; config preserved | `config\` directory survives; executable gone; not in Settings → Apps |
| T-UNINST-03 | Disco installed, DCS integration active | Uninstall → DCS Integration Only | Only export.lua modified | Files intact; Disco still in Settings → Apps; export.lua has no Disco entry |
| T-UNINST-04 | Disco installed, DCS integration with SRS also present | Complete uninstall | SRS entry preserved in export.lua | Only Disco section removed; SRS still intact |
| T-UNINST-05 | Disco installed, exe file locked by running process | Complete uninstall | Locked file scheduled for reboot deletion | Message shown; other files removed; reboot completes cleanup |
| T-UNINST-06 | Disco not installed (orphaned registry from failed install) | Run uninstaller manually | Handles missing log gracefully | Clear error message; no crash |
| T-UNINST-07 | Disco installed, launch from Start Menu uninstaller shortcut | Start Menu → Uninstall Disco | Same as T-UNINST-01 | Identical behavior regardless of launch source |
| T-UNINST-08 | Disco installed, click Cancel on uninstall dialog | Open uninstaller, click Cancel | Nothing happens | No files removed; app still in Settings → Apps |

---

## Group 4: DCS Integration Edge Cases

| ID | Precondition | Steps | Expected | Pass Criteria |
|----|---|---|---|---|
| T-DCS-01 | Both DCS World and OpenBeta installed | Install Disco | Both instances shown on DCSConfigPage | User can select/deselect each independently |
| T-DCS-02 | Both selected | Complete install | Both export.lua files modified | Disco section in both DCS\Scripts\Export.lua and DCS.openbeta\Scripts\Export.lua |
| T-DCS-03 | Saved Games folder relocated to D:\SavedGames | Install | Relocated folder detected | `SHGetKnownFolderPath` returns correct path; integration works |
| T-DCS-04 | export.lua is read-only | Install | Error shown; integration skipped or user prompted | No crash; user gets actionable message |
| T-DCS-05 | export.lua contains syntax error (corrupted) | Install | File backed up; error reported | Backup created; Disco does not make existing corruption worse; user informed |
| T-DCS-06 | Scripts\ directory does not exist in Saved Games | Install | Scripts\ created; Export.lua created | New file with Disco entry created correctly |
| T-DCS-07 | DCS is running during install | Install, proceed through DCS config | Export.lua write succeeds (DCS reads it on map load, not lock it permanently) | Integration succeeds; no file lock error |

---

## Group 5: Error Handling & Rollback

| ID | Precondition | Steps | Expected | Pass Criteria |
|----|---|---|---|---|
| T-ERR-01 | Simulated: inject file copy failure midway (rename target dir read-only) | Start install | Rollback triggered | Files copied before failure are removed; registry clean; export.lua restored |
| T-ERR-02 | Simulated: registry write failure (set HKLM key as read-only via regedit) | Start install | Rollback triggered | Clear error message; system returned to pre-install state |
| T-ERR-03 | Cancel button pressed during file copy phase | Click Cancel | Rollback triggered | Progress shows "Rolling back..."; files removed; app not in Settings → Apps |
| T-ERR-04 | Cancel button pressed after DCS integration | Click Cancel | Rollback includes export.lua restore | Original export.lua restored from backup |
| T-ERR-05 | Cancel button on Welcome or License page (before installation starts) | Click Cancel → Yes | Installer closes | No files written; no registry changes |

---

## Group 6: Path Edge Cases

| ID | Precondition | Steps | Expected | Pass Criteria |
|----|---|---|---|---|
| T-PATH-01 | Install to path with non-ASCII characters: `C:\Données\Disco` | Browse to non-ASCII path | Unicode path handled correctly | Files install, shortcuts work, registry correct |
| T-PATH-02 | Install to path with parentheses: `C:\Program Files (x86)\Disco` | Use that path | No issues | Lua pcall entry uses `[[...]]` so parentheses are safe |
| T-PATH-03 | Windows username contains spaces | Default install, DCS integration | Saved Games path with spaces handled | Export.lua uses `[[...]]` syntax; no path errors |
| T-PATH-04 | Install to path that is exactly MAX_PATH characters | Enter a very long path | Handled gracefully | Either error shown, or path truncation handled; no buffer overflow |

---

## Group 7: Multi-User Systems

| ID | Precondition | Steps | Expected | Pass Criteria |
|----|---|---|---|---|
| T-USER-01 | Two user accounts on PC: Admin and Standard | Admin installs Disco | Standard user can launch Disco | Start Menu shortcut appears for all users (FOLDERID_CommonPrograms used) |
| T-USER-02 | Admin installs; Standard user runs uninstall | Standard user tries to uninstall | UAC elevation prompt shown | Uninstall proceeds after elevation |

---

## Group 8: Silent Install

| ID | Precondition | Steps | Expected | Pass Criteria |
|----|---|---|---|---|
| T-SILENT-01 | Clean VM | `DiscoSetup.exe /S` | Installs silently to default path | No UI shown; app installed; appears in Settings → Apps |
| T-SILENT-02 | Clean VM | `DiscoSetup.exe /S /D=D:\Disco` | Installs to D:\Disco | Correct path used; all shortcuts and registry point to D:\Disco |
| T-SILENT-03 | Clean VM, no DCS | `DiscoSetup.exe /S /NODCS` | Installs without DCS integration | No export.lua modification; no DCS warnings in log |

---

## Regression Test Quick Checklist

Run after every build before release:

- [ ] App appears in Settings → Apps after install
- [ ] Uninstall button in Settings → Apps launches uninstaller GUI
- [ ] Start Menu shortcut launches Disco
- [ ] Desktop shortcut present (if default options used)
- [ ] Export.lua contains Disco section after install
- [ ] Export.lua has no Disco section after complete uninstall
- [ ] No leftover registry keys after complete uninstall
- [ ] No files in install directory after complete uninstall (except user data if KeepData selected)
- [ ] install_log.json present in install directory
- [ ] Silent install `/S` completes without UI and without errors in log
