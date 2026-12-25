# Continuous integration

The workflows in `.github/workflows/` call reusable workflows in `icl-common-infra`, pinned by
commit SHA. Dependabot proposes the SHA bump; the pull request also needs
`tools/ci/sync_cmake.py` run, because the CMake modules are vendored.

## What runs

| Event | Jobs |
|---|---|
| Draft pull request | Policy, Plan, Site, workflow analysis, dependency scan |
| Ready pull request | Above, plus Linux release and sanitizer builds and coverage |
| Merge queue, push to `develop` | Above, plus Linux debug and TSan, macOS, Windows release and ASan |
| Nightly | CodeQL |
| Tag `v*` | Release |

The Plan job reads `.github/ci/plan.json`. A change to documentation only builds nothing; `docs.yml` and
`publish-site.yml` count as documentation, because they build and publish the site and nothing else. A path
the plan does not recognise builds everything.

Publishing the site needs no CI at all: a push to the branch `site` runs `docs.yml` and nothing else, because `ci.yml`
runs for pull requests, the merge queue and `develop` ([Publishing the site](#publishing-the-site)). A push to
`develop` that changes a site file also starts `publish-site.yml`, which waits for the owner's approval before it
publishes ([Publishing the site between releases](#publishing-the-site-between-releases)).

The CodeQL build runs with CMake's C++ module scan off, which the shared `codeql.yml` sets, because CodeQL skips
every file compiled with the flags the scan adds and the run still passes. The log of the `Analyze (cpp)` job says
how much was read: `CodeQL scanned N out of M C++ files`.

A leg whose preset has Tracy ([Profiling](profiling.md)) names `"vcpkg_features": "profiling"`, which also goes into the key of
its vcpkg cache, so it never restores a cache that was saved without Tracy.

## The ESP32-P4 libraries

`esp32-libraries.yml` builds the portable libraries (`libs/sim`, `libs/input`, `libs/audio`, `libs/profile`) with Espressif's
RISC-V toolchain for the ESP32-P4, under the project's warnings as errors and with exceptions and RTTI off, on two compilers:
the one of the ESP-IDF release the firmware is built with (`gate_toolchain`, GCC 15.2 for ESP-IDF v6.1) and the compiler floor
(`floor_toolchain`, GCC 16.1). Both, with the SHA-256 of their archives, are in the `esp32p4` entry of
`.github/toolchain-versions.json`; `tools/esp32/compile_libraries.sh` downloads one, checks the hash before it unpacks it,
and compiles the 21 sources, one object each. Nothing is linked or run: there is no board in CI. Like the phone builds it is
not a required check and runs only when a library, the script or the pins change; run it by hand anywhere with
`gh workflow run esp32-libraries.yml --ref <branch>`. To try it on a computer: `tools/esp32/compile_libraries.sh
<toolchain> <sha256> [directory]`.

## Phones and tablets

Two workflows, `android-build.yml` and `ios-build.yml`, build the game for a device and look inside what they made. They
are **not** required checks and not on the merge queue: they run on a pull request or a push only when something the
build reads changes, because a required check that a path filter keeps from running never reports, and because the Qt kits
are several gigabytes and a macOS runner costs a multiple. Run one by hand anywhere with
`gh workflow run android-build.yml --ref <branch>`.

- **Android** (Linux runner): Qt's Android kit and the Linux host kit from aqtinstall, the NDK, platform and build tools
  of `.github/toolchain-versions.json` (`android.*`) from the runner's SDK, the runner's JDK 17, the vcpkg toolchain
  chained to Qt's, and the `qtsensors` module. The `android-arm64-debuggable` preset makes a debug-signed APK, and
  `verify_apk.sh` reads it: the application id, the version, the platform levels, **no permission but the vibrator**,
  `arm64-v8a` only, the library, the icon and the
  signature. The APK is uploaded for 14 days.
- **iOS** (the `xcode-27` runner, Xcode 27 and the iOS 27 SDK): Qt's iOS kit and the macOS host kit, the `ios-release` preset
  through Xcode, unsigned, and `verify_app.sh` reads the bundle, which fails a build made with an SDK older than 27
  (`DTSDKName`). The signed build of `release.yml` runs on the same runner.

What they have **not** shown, and a device has to: that the program starts, that it draws at the size of the screen, that
touch and tilt work, that the sound plays and the audio session behaves, and that a package installs. Nothing runs the
program here: there is no emulator job, because a hosted emulator needs hardware acceleration and an image download that
is not reliable enough to stand behind a green tick.

Signing is the owner's. These two workflows use no secret.

**The App Store pictures** come from `store-screenshots.yml`. It builds the `ios-simulator` preset on the same runner. Then,
on `macos-15-intel`, whose Simulators run x86_64 programs, `tools/store/capture.sh` starts the game in an iPhone and an iPad Simulator of the sizes Apple asks for, once for each
screen, and keeps the pictures as the artifact `store-screenshots` for 30 days. It fails when a screen does not come up or a
picture has the wrong size. It runs by hand, and on a pull request that changes how the pictures are made; it is not a
required check and uses no secret. The build can start on a named screen (`SNAKE_STORE_SCENES`), which no release can.

**The signed iPhone and iPad build** is the `ios` job of `release.yml`. It and the `Game Center` workflow (below) are the
only places a secret is used for iOS. It is off until the owner sets a repository variable: `SIGN_IOS_UPLOAD=true` for
**TestFlight**, or `SIGN_IOS_ADHOC=true` for an
ad-hoc IPA. It imports the Apple Distribution certificate and this repository's provisioning profile with
`import-ios-signing`, configures with `SNAKE_IOS_SIGNING_TEAM`, `SNAKE_IOS_SIGNING_PROFILE` (both read out of the profile; see
`mobile.cmake` for why the application target alone is signed) and `SNAKE_IOS_BUILD_NUMBER` (the number of the run), archives
and exports with `export-ios-ipa`, and checks the IPA with `verify_app.sh --signed` (`--store` for TestFlight). For TestFlight
it then has Apple validate the build and, for a tag or a manual run with `upload_testflight`, uploads it
(`upload-testflight`). The actions are in `icl-common-infra` (`docs/ios-signing.md` there says where each secret comes
from). A run on a branch (`gh workflow run release.yml --ref <branch>`) publishes nothing. An ad-hoc IPA is the workflow
artifact `ios-adhoc` for 7 days and goes to the release only if `IOS_IPA_ON_RELEASE` is `true`; it carries the UDIDs of the
devices, and neither place is private in a public repository. How to install is in
[Installing on an iPhone or iPad](ios-install.md). The Android upload key is a later step.

### Game Center

`game-center.yml` keeps Game Center in App Store Connect the same as
`apps/snake/packaging/ios/game-center/components.json`: the four leaderboards and the twelve achievements, with their
names, descriptions and images. The file is the record, and `tools/game-center/sync_app_store_connect.py` does the work
with the App Store Connect API key the signed build uses (`APPSTORE_API_KEY_ID`, `APPSTORE_API_ISSUER_ID`,
`APPSTORE_API_PRIVATE_KEY`). It needs Python 3 and `openssl`, which the runner has, and nothing else. It is **not** a
required check, for the reason above.

| When | What runs |
|---|---|
| A pull request that changes the file, an image or the script | **Check the file and the images.** No secret is used. |
| A push to `develop` that changes one of them | The check, then **Say what would change**: it asks Apple what is there and writes the difference in the summary of the run. If there is one, **Make the changes** waits in the `release` environment, and runs when the owner approves it. |
| `gh workflow run game-center.yml` | The check and **Say what would change**. Nothing is changed. |
| `gh workflow run game-center.yml -f apply=true`, on `develop` | As a push: the changes are made when the owner approves. |

What the script does with a difference:

- **A leaderboard or an achievement that is missing** is made, with its first version, its words and its image.
- **Points, a reference name, a score format** and the like are changed on the component.
- **Words or an image** are kept in numbered versions. A version that has not been sent to Apple is changed in place. A
  version that is live cannot be changed, so the script starts the next one; the owner sends it for review with a version
  of the app. A version that is with Apple (waiting, in review, accepted, pending release) is left alone, and the run
  says so.
- **Something in App Store Connect that the file does not have** is named and left alone.

What it never does: delete or archive anything, change an identifier (Apple does not allow it), add a component to a
version of the app, submit one for review or release one. Those stay with the owner, in App Store Connect.

It follows version 2 of the Game Center part of the App Store Connect API; version 1 is deprecated. The tests
(`tools/tests/test_game_center_sync.py`) run it against a stand-in for App Store Connect, so they need no key and reach
nobody. A dry run (`gh workflow run game-center.yml`) first reached App Store Connect on 22 December 2026 and listed 41
changes to make. Read the summary of a dry run before approving anything. To try it on a computer with a key of your own:
`python3 tools/game-center/sync_app_store_connect.py` says what would change, and `--validate` checks the file without
a key.

## The Snake pages

The game's public pages (home, How to play, Features, FAQ, What's new, Privacy, Support, Accessibility, Press) are
Markdown files in `docs/` whose body is plain HTML, drawn by `tools/docs/theme/marketing.html`. They are served by
iainchesworthlabs.com under `/snake/`. They are script-free, because a preview blocks every script, and every link on them
is relative, so they work under a preview address. The developer pages in `docs/` (building, architecture, testing, this
page, releasing and the rest) are not published: `exclude_docs` in `mkdocs.yml` lists them. A new developer page goes in
that list. The look is the company site's shell:

- `tools/docs/site-kit/v1/` is a **pinned copy** of the company kit (`icl.css`, the header and footer, the palette checker).
  Nothing is fetched at build or run time. `tools/docs/site_shell_hook.py` lets the templates include the kit's header and
  footer, puts `data-app="snake"` on any page that lacks it and copies `icl.css` to `assets/icl.css` of the site. To move to
  a newer kit, copy the files of its `/assets/v1/` folder over the copy, with the same layout (the checksum file is
  `kit/SHA256SUMS.txt`, the version `kit/VERSION.txt`), run `check_site_kit.py` and note the version in the pull request.
- `docs/theme.css` is the Snake palette: eight colour roles, light and dark, in one file. Its colours are the game's own,
  sampled from the app icon (see the comment at the top of the file). To change a colour, change that file only.
- `docs/assets/snake.css` is the layout the shell does not have. It uses the shell's variables and holds no colour.
- `tools/ci/check_site_kit.py` fails when a file of the copy differs from the kit's `SHA256SUMS.txt`, or the palette fails
  the company's checker (`check-palette.mjs`, Node 20 or later: shape, and WCAG 2.2 AA contrast against the shell's neutrals).
- `tools/ci/check_site_pages.py` builds the site (`mkdocs build --strict`) and fails on a page that has no title, no canonical
  address, no `lang="en-AU"` or not one `h1`; a page that has a `<script>` (except JSON-LD), a `<style>` or `style=`, loads
  anything from another host, links to an email address or uses a picture that does not show the game as built
  (`STALE_PICTURES` in the check: the renders of the design mock); an `<img>` with no `alt` attribute (`alt=""` is for a
  picture that only decorates), with an alt that is a file name or shorter than 10 characters, with no `width` and
  `height` in pixels, or, for a PNG, with a width and height of another shape than the file's; a link to a file or an anchor that is not in the built
  site, or to `/snake/` instead of a relative link; and a built site that lacks `privacy/` or `support/` (a store listing will
  print them, and they never move) or one of the other pages.

Both run in the **Site** job of `ci.yml`, which `CI Status` waits for, and `tools/ci/precheck.py` runs them after the shared
precheck (the page check is skipped there when `mkdocs-material` is not installed:
`pip install -r requirements/docs.txt`). Their unit tests are `tools/tests/test_check_site.py`: the Site job runs them, and
CTest runs them as `tools.site_checks` with the label `unit` when Python 3 is found (the tests that run the palette checker
skip themselves without Node). `tools/tests/test_publish_site.py` runs with them and checks the wiring of the publication.

#### Pictures on the pages

Only real pictures go on the pages: the icon, and screenshots of the game itself. `docs/design/screenshots/` are renders of
the design mock and stay off (`STALE_PICTURES`). The screenshots are `docs/assets/img/snake-*.png`: the title, game,
leaderboard and achievements screens in the computer layout (1100 by 700 pixels) and the phone layout (390 by 844 pixels).
A change to one of those screens in the game means taking its picture again. They were taken from a Windows build of
the game, by rendering `Main.qml` off screen with the software renderer, as `apps/snake/tests/test_screens.cpp` does,
with the game's own font (the TrueType files of `apps/snake/fonts/`; the prebuilt Qt used cannot read woff2) and
made-up names on the leaderboard (MAYA, LEO, JUNO, KAI, POPPY, SAM). They were not taken on a phone or on Linux or
macOS, and the pages say "the phone layout", not "an iPhone". To take them again, do the same at the same sizes,
**look at each picture**, and update the alt text and the `width` and `height` in the markup (a unit test compares
them with the files). A frame of CSS around a picture (`.sk-window`, the shell's `.icl-device`) is fine; a frame
around a screen nobody has looked at is not, and neither is badge or logo artwork that was not supplied.
A photo of the ESP32-P4 board and a screenshot from a real
iPhone or iPad are the owner's to supply: the places for them are `OWNER DECISION` comments in `docs/index.md` and `docs/press.md`.

A change to a page needs no changelog fragment: the pages are under `docs/` and `tools/`. A change to the game does.

### Publishing the site

`docs.yml` builds the site on every pull request that touches `docs/**`, `mkdocs.yml`, `requirements/docs.txt`,
`tools/docs/**` or the workflow, and publishes it, as Field Test does, with the shared `docs-deploy-aws.yml`:

| Event | What happens |
|---|---|
| Pull request from this repository | The site is built and uploaded to `https://iainchesworthlabs.com/_preview/snake/pr-<n>/` through the preview role (`_preview/snake/*` only). One comment on the pull request carries the address. A preview needs the secrets below; without them the step says so and is skipped. |
| Pull request closed | The preview is deleted. |
| Push to the branch `site` | The site is synced to `snake/` of the bucket with `--delete` and the path is invalidated, through the production role (`snake/*` only). It refuses any other ref. |

A merge to `develop` does not publish by itself. The branch `site` holds the commit that the site was last built from, and
two things move it, both with the release bot's App token (a push made with `GITHUB_TOKEN` does not start workflows):

- **A release** moves `site` to the tag, once the release exists: the job `site` of `release.yml`, which is the shared
  `site-move.yml` of `icl-common-infra` ([The site](releasing.md#the-site)). A release candidate moves it too, so the site
  describes the latest release.
- **A pages-only change** goes live between releases with `publish-site.yml` ([below](#publishing-the-site-between-releases)).

Every push to `site` starts `docs.yml` and nothing else. The job `guard` (the shared `site-guard.yml`) checks the push
first: it may change site files and nothing else, unless it moves `site` to a release. The pages are built and deployed
only when it passes.

The `site-publish-only` ruleset lets the release bot, and nothing else, create or move `site`, with no deletion and no
force push, because the company site's deploy role trusts a push to that branch. `branch-names` lets the name `site` exist.

It replaces the earlier publication to GitHub Pages (`https://iainchesworthlabs.github.io/snake/`), which went out on a push
to `main`, and the short-lived deploy on a push to `develop`. The setup is the owner's, once:

1. In `icl-site`, set `publishRef: 'site'` on the `snake` entry of `APPS` in `infra/lib/apps.ts` (slug `snake`, repo
   `iainchesworthlabs/snake`, its numeric repository id, the role `icl-site-deploy-snake`), and run the site stack's
   `cdk deploy`. The role then trusts a push to `site` and a pull request of this repository, and no longer a push to `develop`.
2. Set the repository secrets `DOCS_ROLE_ARN`, `DOCS_PREVIEW_ROLE_ARN`, `DOCS_BUCKET` and `DOCS_DISTRIBUTION_ID` from the stack's
   outputs. The release bot's `RELEASE_BOT_APP_ID` and `RELEASE_BOT_PRIVATE_KEY` have to reach the repository too.
3. Apply the rulesets: `branch-names` (updated) and `site-publish-only` (new, with the release bot's App id in place of
   `__RELEASE_BOT_APP_ID__`). `site-publish-only` may be applied before or after the first publish; `branch-names` must come first.
4. Create the environment `site-release` with the owner as its required reviewer ([below](#publishing-the-site-between-releases)).
5. Make the branch `site`: a release creates it. Until it exists `publish-site.yml` says so and publishes nothing. If the
   production deploy fails, the job *Explain a failed deploy* says what to check.
6. Point the repository's homepage (and `homepage` and `pages` in `.github/repo-settings.json`) at
   `https://iainchesworthlabs.com/snake/` and turn Pages off.

#### Publishing the site between releases

A release moves `site`, so a fix to a page would wait for the next release. `publish-site.yml` puts a change that touches
only site files live without a release and without the application CI. The whole flow is the shared one of
`icl-common-infra` (`docs/using.md`, "Publishing the site between releases"), the same in every repository that has a site.

**The site paths.** `tools/docs/site_paths.json` is the one list of what the pages are made of: each published page of
`docs/` by name, `docs/theme.css`, `docs/icl-app.json` (the tile on the company site), `docs/assets/`, `mkdocs.yml`,
`requirements/docs.txt` and `tools/docs/`. The `paths:`
of the push trigger in `publish-site.yml` is the same list. `tools/tests/test_publish_site.py` fails when the two differ,
when a file that MkDocs publishes is missing from them, and when they take in the game, its build or a developer page. A
new page goes in both. To take a page down between releases, delete the file and leave its line in the list, so that the
publish deletes it from `site` too. The list leaves out `docs/design/` (the build reads the game's font from it, and a test
reads the colour tokens), the developer pages, the source, the build files, the workflows and the changelog.

**What the workflow does.** A push to `develop` that changes a site path starts it, and so does a run by hand:

```bash
gh workflow run publish-site.yml --ref develop
```

1. `plan` compares the site paths of that commit with the site paths of `site` and writes the files that would change into
   the job summary (A added, M changed, D deleted). When nothing differs it says so and the run ends.
2. `release` runs in the environment `site-release` and waits there until the owner approves it. Then it makes one commit:
   the tree of `site` with each file under a site path replaced by its version in that commit, with `site` as its only
   parent. It pushes the commit to `site`, never forced, so the push is a fast-forward or it fails.
3. The push starts `docs.yml`, which builds and deploys.

Runs go one at a time, in the order of the pushes, and a run that is waiting is not cancelled by a later one. Each run
publishes the site files of the commit that started it, so approve the newest run when there is more than one. A run whose
commit is already in the history of `site` (a release was cut after it) publishes nothing. To publish the same commit
again, re-run the Docs run of the last push to `site`.

**A workflow reaches `site` with a release.** A push to `site` runs `docs.yml` as it is on `site`, so a change to
`docs.yml` takes effect at the next release, not at the next publish.

**The environment `site-release`.** The workflows name it and the owner creates it, because a pull request does not change
repository settings. Without a required reviewer the environment does not wait, and the workflow publishes at once. This
makes it, with the person who runs it as the reviewer (PowerShell):

```powershell
$id = gh api user --jq .id
$body = ConvertTo-Json -Compress -Depth 5 -InputObject @{ reviewers = @(@{ type = "User"; id = [int]$id }); deployment_branch_policy = $null }
$file = Join-Path $env:TEMP "site-release.json"
[System.IO.File]::WriteAllText($file, $body, (New-Object System.Text.UTF8Encoding($false)))
gh api --method PUT repos/iainchesworthlabs/snake/environments/site-release --input $file
Remove-Item $file
```

Approve a waiting run in Actions (*Publish the site*, *Review deployments*) or in the GitHub mobile app.

## The description of a pull request

The squash merge uses the description as the commit message, and Policy rejects the attribution lines that Claude Code adds
to a description. The shared `strip-pr-footer.yml` of `icl-common-infra` removes those lines and changes nothing else. It runs
in `ci.yml` before Policy, when a pull request is opened or pushed to. `strip-footers.yml` calls the workflow of the same
name after an edit, and also cleans issues, comments and reviews. They take `issues: write` and `pull-requests: write` at most, and no secret, and skips a fork and Dependabot, where the token is read-only. It does not change
commit messages.

Policy reads the description as it is when the job runs. An edit does not start CI, so after a correction by hand, re-run the
failed Policy job.

## Required checks

Two jobs defined in `ci.yml` are the required checks: **CI Status** and **Scan dependency diff**.
CI Status (which includes the Site job) fails when any job failed or was cancelled, and when a job the plan asked for was
skipped. Do not require checks from the called workflows by name; their names carry the caller's
job name as a prefix.

## Run the checks locally

```bash
python3 tools/ci/precheck.py
```

It needs a checkout of `icl-common-infra` next to this repository or in `ICL_COMMON_INFRA`.
