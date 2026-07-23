# Release Candidate Engineering Plan

MiniEngine can move from beta-ready to release-candidate status when the project proves the same core workflows on clean machines, packaged builds, and real tester projects. The RC target is not "more features"; it is evidence that the existing editor/runtime loop is stable, recoverable, documented, and repeatable.

Use `docs/RC_ROADMAP.md` as the step-by-step progress tracker from the current beta-track state through smoke testing.

## RC Definition

An RC build should satisfy these gates:

- Clean Windows Debug and Release builds from documented dependencies.
- Fresh project creation works for blank, guided, and Lua gameplay templates.
- Existing alpha/beta sample projects open without migration surprises.
- Play mode, Lua reload, scene save/load, prefab save/load, and package build workflows have automated or manual evidence.
- Packaged builds launch on a machine without the source tree.
- Onboarding, Project Health, Script Errors, Build Settings, and Machine Tuning all fail with readable messages instead of crashes.
- No generated outputs, local paths, benchmark CSVs, or machine-specific config are required for source users.
- Known limitations are documented in release notes instead of discovered by testers.

## Programmatic Gates To Add

1. Hosted build proof
   - Add a CI job that restores dependencies, builds `Engine`, `Demo`, and `Tests`, and archives logs.
   - Keep local `tools/verify-debug-x64.ps1` as the developer mirror of that CI path.

2. GUI smoke coverage
   - Add a small editor smoke runner that creates a disposable project, opens the editor long enough to initialize panels, and captures a screenshot/log.
   - Validate that high-priority panels can open: Startup, Scene, Details, Assets, Project Health, Script Errors, Onboarding Guide, Build Settings, Machine Tuning.

3. Template and onboarding proof
   - Promote `tools/run-onboarding-template-smoke.ps1` into the release gate.
   - Add checks that tutorial docs links referenced by `Config/onboarding.json` resolve inside the repo.

4. Package/runtime proof
   - Build a Development package from a guided project.
   - Launch the packaged exe hidden for a short smoke window.
   - Verify copied `Assets/Scripts`, startup scene, settings, and logs are present.

5. Compatibility/migration proof
   - Keep frozen fixture projects for at least one alpha and one beta project.
   - Add a no-launch migration audit that opens scenes, verifies entity references, and records warnings.

6. Crash and recovery proof
   - Add automated checks for autosave/recovery snapshot creation.
   - Confirm malformed JSON/config/scene files produce console diagnostics and do not throw through third-party parsers.

7. Performance baseline proof
   - Add a non-benchmark default performance report for renderer stats, asset scan counts, scene entity counts, Lua load counts, and package size.
   - Keep machine tuning optional and user-triggered, but include a saved report path and a clear restart prompt.

8. Release artifact manifest
   - Generate a release manifest containing version, commit SHA, build profile, included scenes, copied assets/scripts, package size, and checksum.
   - Store the manifest with the package and mention it in release notes.

9. Install/update contract
   - Generate `Config/install_manifest.json` for every RC package.
   - Generate `Build/Reports/rc-update-feed.json` for release review or future launcher use.
   - Validate file hashes and manifest/feed agreement with `tools/verify-rc-install-update.ps1`.
   - Keep updates portable-first and side-by-side by default until a real installer is introduced.

10. External beta evidence
   - Require at least a small set of tester reports covering fresh install, first project, script edit, play mode, and packaging.
   - Track blockers by severity and close every crash/data-loss/blocking workflow issue before RC.

## Engineering Priorities

The next useful work should focus on these in order:

1. Make editor workflows more observable: logs, status panels, and clear user-facing recovery actions.
2. Add GUI smoke automation around the real editor instead of only command-line tools.
3. Freeze sample/template projects and audit them every release.
4. Harden package output so testers do not need source-tree assumptions.
5. Add release manifest/checksum generation.
6. Build CI parity with local verification scripts.
7. Tighten docs so every panel with an error state links to a fix page or tutorial.

## RC Exit Criteria

MiniEngine is RC-ready when a fresh contributor can build it, a fresh tester can create a guided project, a packaged game can run away from the source tree, and all critical workflows have evidence from either automation or manual QA. Any remaining issues should be known limitations, not surprises.
