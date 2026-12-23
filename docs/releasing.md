# Releasing

1. Merge pull requests into `develop`. Each user-visible change brings a changelog fragment.
2. Assemble the changelog on `develop` with a pull request:
   `python3 <icl-common-infra>/scripts/changelog_tool.py assemble --version 1.2.0 --date YYYY-MM-DD`.
   A final release needs the `## [1.2.0]` section this creates, and the Release workflow fails at its
   first job without it. A pre-release (`v1.2.0-rc.1`) can skip this step: its notes are the fragments
   still in `changelog.d/`, which stay there for the final release. `changelog_tool.py notes --version 1.2.0
   --allow-pending` prints the notes a release would get.
3. Tag the merge commit: `git tag -s v1.2.0 && git push origin v1.2.0`. The tag must point at a
   commit on `develop` and must be semantic version form; a suffix such as `-rc.1` makes a pre-release.
   The version before the suffix must equal `VERSION` in `project()` in `CMakeLists.txt` and `version`
   in `vcpkg.json`; the Release workflow stops at its first job when it does not, so change them in the
   pull request that assembles the changelog.
4. The Release workflow builds the Linux, macOS and Windows packages. Windows binaries are handled
   according to the `SIGN_WINDOWS` repository variable: `false`, `test` or `production`.
   Each package holds `LICENSE`, `LICENSES/`, `THIRD-PARTY-NOTICES.txt` and `SOURCE.txt` (the commit it was
   built from), which `icl_install_qt_app` in `apps/snake/CMakeLists.txt` installs. The notices are generated
   from the licence file of each runtime dependency, so adding a dependency to `vcpkg.json` without a licence
   file in its port stops the configure step. Test-only packages are listed in `NOTICE_EXCLUDE`.
   The Linux package must start on glibc 2.39 (Ubuntu 24.04): the `check-glibc-floor` action of icl-common-infra fails the package job when a
   program or library in it needs a newer one, which a build on a newer runner can do with a single function.
   The package job starts the installed program (`snake --version`), which needs no display, so a package that lacks a
   library fails before anything is published. To try the packaging without a tag, run the workflow on a branch:
   `gh workflow run release.yml --ref <branch>`. It builds and uploads the three packages and publishes nothing.
5. The publish job waits for approval in the `release` environment, then writes `SHA512SUMS`,
   detached GPG signatures, an SPDX SBOM and build provenance, creates the GitHub Release, and for a
   final release fast-forwards `main` to the tag.

`main` only ever moves by that fast-forward. The docs site is not deployed from `main`: a push to the branch `site` deploys it.

## The site

The live site (<https://iainchesworthlabs.com/snake/>) describes the latest published release, a release candidate
included. After the publish job has made the release, the job `Move the site branch` moves the branch `site` to the tag,
and `docs.yml` builds the pages of that tag and deploys them. So `docs/whats-new.md` should name the release in the pull
request that assembles the changelog, and the pages of a release are the ones in its tag. Check the run of `Docs` that the
push to `site` started.

The move is always a fast-forward. Between releases a change to the pages alone can go live without a release
([Publishing the site between releases](ci.md#publishing-the-site-between-releases)), which puts commits on `site` that the
tag does not have. The job compares the tag with `site`:

- No branch: it is created at the tagged commit.
- The tag is ahead of `site`, or the same: `site` moves to the tagged commit.
- Both have commits the other lacks (after a pages-only publish): a merge commit with the tree of the tag, with `site` and
  the tag as its parents, and `site` moves to it. The pages published in between are in the tag already, because they came
  from `develop`.
- `site` is already past the tag (a re-run of an old release): it is left alone, and the job says so.

### The website at each release

The website is part of a release. Do these steps for each final release.

In the pull request that assembles the changelog, so that they are in the tag:

1. **The pages.** Add the version and its date to `docs/whats-new.md`. Change the version in the download card of
   `docs/index.md`. Then read `docs/index.md`, `docs/features.md`, `docs/how-to-play.md`, `docs/faq.md`, `docs/press.md`,
   `docs/support.md`, `docs/accessibility.md` and `docs/privacy.md`, and correct what the release changes. Write the pages in
   simple English, by the rules of ASD-STE100.
2. **The pictures.** If a screen looks different or its text changed, take the eight pictures again:

   ```bash
   SNAKE_SITE_PICTURES="$PWD/docs/assets/img" <build folder>/apps/snake/snake_ui_tests "[.site-pictures]"
   ```

   It writes `snake-desktop-*.png` and `snake-phone-*.png` with example names on the leaderboard. Look at each picture before
   you commit it, because the games in them are different each time.
3. **The tile.** `docs/icl-app.json` is what the company site shows for Snake in its product lists, such as
   <https://iainchesworthlabs.com/games/>. Correct the summary, the platforms (`tags`, four at most) and the `status`.

After the release:

4. Check that the `Docs` run passed, and look at <https://iainchesworthlabs.com/snake/>.
5. If `docs/icl-app.json` changed, deploy the company site again, because it reads the file only when it is deployed: in
   `iainchesworthlabs/icl-site`, select *Re-run all jobs* on the latest `site-deploy` run. Then look at the tile.
6. When the App Store has the app for the first time, do [After approval](app-store.md#after-approval).

## Verifying a download

```bash
gpg --verify SHA512SUMS.asc SHA512SUMS
sha512sum --check SHA512SUMS
gh attestation verify <file> --repo iainchesworthlabs/<repository>
```

The public key is `docs/signing-key.asc`. Its fingerprint is published in `SECURITY.md` of the organisation `.github` repository.

## Windows test signing

Test-signed files carry `-testsigned` in the name and are accepted only on machines that trust the
personal CA. They attach to pre-releases and workflow artifacts only. See
`docs/test-signing.md` in `icl-common-infra`.
