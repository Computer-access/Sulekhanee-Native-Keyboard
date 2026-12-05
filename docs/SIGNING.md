# Code signing

Windows shows a warning ("unknown publisher", SmartScreen) for unsigned programs.
Keyboard DLLs and the installer should therefore be signed. Two ways:

## 1. Free signing for open-source projects: SignPath Foundation (recommended)
The [SignPath Foundation](https://signpath.org) signs open-source software for free with
its own certificate, when the binaries are built from the public source by GitHub Actions.
This project is prepared for it (`.github/workflows/build.yml`).

### Conditions of the SignPath Foundation (already met in this repository)
- OSI-approved licence: GPL-3.0-or-later (`LICENSE`).
- The README has the **Code signing policy** section: the attribution line, the team roles
  (committers and reviewers, approvers) and the privacy policy (also `PRIVACY.md`).
- Every signed file carries the same product name (`Sulekhanee Native Keyboard`) and
  product version. Both come from `tools/languages.py` (`PRODUCT_NAME`, `VERSION`):
  `gen_tables.py` writes `generated/version.h`, which `src/tsf/tsf.rc`, `src/kbd/kbd.rc`
  and `src/settings/settings.rc` use, and the NSIS include it writes for the installer.
  Change the version only in `tools/languages.py`.
- Binaries are built only by GitHub Actions from this public source.

### Conditions for the team
- Every member with write access, and every SignPath user, has two-factor (MFA) sign-in.
- Each release signing request is **approved by hand** in SignPath by an approver
  (an owner of the Computer-access organization).
- Do not sign anything that is not built from this repository.

Steps (done once by the project owner):
1. Publish the repository on GitHub (public), with the GPL-3.0 licence (already in `LICENSE`).
2. Apply at https://signpath.org/apply - describe the project, link the repository.
   SignPath checks the project and creates an organization and a project for it.
3. In SignPath, create two **artifact configurations** for the project:
   - `binaries`: the zip from GitHub contains `SULEKHANEE_*.dll`, `kbdsul*.dll` and
     `SulekhaneeSettings.exe`; sign every `.dll` and `.exe` (Authenticode), with the
     restriction product name = `Sulekhanee Native Keyboard`.
   - `installer`: the zip contains `SulekhaneeNativeKeyboard-Setup-*.exe`; sign it.
4. Link SignPath to the GitHub repository (Trusted Build System: GitHub.com) and create an
   API token for CI.
5. In GitHub, repository **Settings, Secrets and variables, Actions**:
   - secret `SIGNPATH_API_TOKEN` = the API token
   - variables `SIGNPATH_ORGANIZATION_ID`, `SIGNPATH_PROJECT_SLUG`,
     `SIGNPATH_POLICY_SLUG` (`test-signing` first, `release-signing` when approved)
6. Push a tag such as `v0.2.0`. The workflow builds, sends the binaries for signing, builds
   the installer from the signed binaries, signs it, and publishes the release.

Without the variables, the workflow still builds everything, unsigned.

## 2. Your own certificate (optional)
If you have an Authenticode certificate in your Windows certificate store and the Windows
SDK (`signtool.exe`), `sign.cmd` signs the local build:

    set SIGN_CERT_SHA1=<certificate thumbprint>
    sign.cmd

It signs `build\SULEKHANEE_*.dll`, the layout DLLs in `build\kbd\`, `build\SulekhaneeSettings.exe` and, if present, the installer in
`output\`. Run it after `build.cmd` and again after `build_installer.cmd`.
