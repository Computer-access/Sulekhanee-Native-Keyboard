# Code signing

Windows shows a warning ("unknown publisher", SmartScreen) for unsigned programs.
Keyboard DLLs and the installer should therefore be signed. Two ways:

## 1. Free signing for open-source projects: SignPath Foundation (recommended)
The [SignPath Foundation](https://signpath.org) signs open-source software for free with
its own certificate, when the binaries are built from the public source by GitHub Actions.
This project is prepared for it (`.github/workflows/build.yml`).

Steps (done once by the project owner):
1. Publish the repository on GitHub (public), with the GPL-3.0 licence (already in `LICENSE`).
2. Apply at https://signpath.org/apply - describe the project, link the repository.
   SignPath checks the project and creates an organization and a project for it.
3. In SignPath, create two **artifact configurations** for the project:
   - `binaries`: the zip from GitHub contains `SULEKHANEE_*.dll` and
     `SulekhaneeSettings.exe`; sign every `.dll` and `.exe` (Authenticode).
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

It signs `build\*.dll`, `build\SulekhaneeSettings.exe` and, if present, the installer in
`output\`. Run it after `build.cmd` and again after `build_installer.cmd`.
