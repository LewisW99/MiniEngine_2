# MiniEngine Alpha Readiness

This document is the source-of-truth readiness ledger for a public alpha. It separates automated no-launch checks from manual checks that still require a real editor/package playthrough.

## Current Readiness

Status: internal alpha hardening.

Estimated public-alpha readiness: 75%.

Evidence-backed gate coverage with no recorded manual pass: 70%.

Public-alpha release candidate: not ready until `tools/alpha-release-candidate.ps1 -RequireManual` passes.

Reasons:

- Build, packaging preflight, validation, milestone audit, and no-benchmark tuning/profile planning are scriptable.
- Regression coverage exists for ECS, serialization, jobs, project context, assets, scripting, templates, and tuning contracts.
- The Retro PSX sample can be packaged by local QA scripts.
- Manual confidence is still incomplete: editor launch, project creation, sample play mode, packaged runtime launch, and clean-machine testing need a repeatable human pass before a public binary.

The readiness estimate and evidence-backed gate are intentionally separate. The estimate is an engineering judgement about how close the project feels to public alpha. The evidence-backed gate is stricter and only counts automated checks plus recorded manual QA evidence.

M120 is the current roadmap endpoint for alpha candidacy. It provides an auditable release-candidate report, command-driven manual evidence tooling, a generated manual QA checklist, session-aware recording, a generated manual QA runbook, a reviewable evidence pack, closeout reporting, and a beta-planning handoff, but it does not turn missing manual GUI/package evidence into a pass.

## Automated Alpha Checks

These should be checked by `tools/alpha-readiness.ps1` and release readiness:

- Required repository files exist: `README.md`, `LICENSE`, `CHANGELOG.md`, `VERSION`, `Roadmap.md`, and `MiniEngine.Editor.slnf`.
- Required docs exist: build, source/binary setup, dependencies, getting started, first game tutorial, beta tutorial index, task tutorials, reactive onboarding, template authoring, troubleshooting pages, manual alpha QA, packaging, scripting, Lua API reference, Lua beta UX, component reference, Retro PSX tutorial, renderer beta contract, QA, testing, performance baseline, performance beta workflow, sample/template beta workflow, beta release operations, beta tester guide, release checklist, public roadmap, known limitations, and this readiness ledger.
- Required tools exist: build, regression wrapper, release readiness, package smoke/preflight/audit, project/asset validation, machine tuning plan/inspection, alpha readiness, alpha candidate reporting, onboarding status, performance/sample/docs/release/external beta smoke tooling, and manual QA evidence tooling.
- Required sample exists: `Samples/RetroPSXVerticalSlice/RetroPSXVerticalSlice.meproj`.
- Generated reports are kept under ignored `Build/Reports/` paths.

## Manual Alpha Checks

These still require a local user or clean-machine tester:

- Launch `x64/Debug/Demo.exe`.
- Let first-run machine profile handling complete or verify the current `engine.cfg` is accepted.
- Create a fresh project.
- Open `Samples/RetroPSXVerticalSlice`.
- Enter play mode and confirm player/camera/script/audio/UI basics.
- Build a playable project package.
- Launch packaged `Game.exe` outside the source tree.
- Confirm runtime logs and metrics are written.
- Review known limitations and release notes before tagging.

To create a manual QA evidence file:

```powershell
.\tools\write-alpha-manual-qa-template.ps1
```

To see the current manual checklist and generate a step-by-step Markdown guide:

```powershell
.\tools\start-alpha-manual-qa-session.ps1 -Tester "Name" -Machine "Windows 11 desktop" -Build "0.1.0-alpha Debug x64"
.\tools\list-alpha-manual-checks.ps1
.\tools\write-alpha-manual-checklist.ps1
```

The generated checklist is written to `Build/Reports/alpha-manual-checklist.md`. The permanent guide is `docs/MANUAL_ALPHA_QA.md`.

Generate the ordered runbook before a real pass:

```powershell
.\tools\write-alpha-qa-runbook.ps1
```

The runbook is written to `Build/Reports/alpha-manual-qa-runbook.md`.

Fill in the generated `Build/Reports/alpha-manual-qa.json`, mark completed checks with `"passed": true`, then rerun:

```powershell
.\tools\alpha-readiness.ps1
```

Prefer command-driven updates for real manual passes:

```powershell
.\tools\record-alpha-manual-check.ps1 -CheckId editor_launch -Passed -Notes "Reached editor shell on Debug x64." -CreateIfMissing
.\tools\show-alpha-manual-qa-status.ps1
```

Inspect the evidence file directly:

```powershell
.\tools\inspect-alpha-manual-qa.ps1
.\tools\inspect-alpha-manual-qa.ps1 -RequireComplete
```

Smoke-test the manual evidence tools on disposable data:

```powershell
.\tools\run-alpha-manual-qa-smoke.ps1
```

The smoke output is tooling proof only. It is not release evidence and must not be used as a substitute for a real editor/package/clean-machine pass.

Inspect the clean-machine subset of manual evidence:

```powershell
.\tools\inspect-clean-machine-evidence.ps1
.\tools\inspect-clean-machine-evidence.ps1 -RequireComplete
```

Generate a compact evidence summary and review pack:

```powershell
.\tools\summarize-alpha-evidence.ps1
.\tools\write-alpha-evidence-pack.ps1
```

Generate roadmap closeout and beta-planning inputs:

```powershell
.\tools\audit-roadmap-completion.ps1
.\tools\write-beta-roadmap-input.ps1
.\tools\run-roadmap-closeout-smoke.ps1
```

Smoke-test the strict certification path with disposable complete evidence:

```powershell
.\tools\run-alpha-certification-smoke.ps1
```

Certification smoke proves the tooling path can reach `publicAlphaReady: true` when evidence is complete. It is not release evidence.

To generate the public-alpha candidate verdict:

```powershell
.\tools\alpha-release-candidate.ps1
```

To strictly certify alpha readiness, requiring every manual check to be recorded:

```powershell
.\tools\alpha-release-candidate.ps1 -RequireManual
```

## Public Alpha Exit Criteria

Public alpha is ready when:

- `tools/qa-release.ps1` passes locally.
- `tools/alpha-readiness.ps1` reports no automated errors.
- `tools/alpha-release-candidate.ps1 -RequireManual` reports `publicAlphaReady: true`.
- A manual alpha pass has been completed and recorded.
- The sample package launches on a clean Windows machine without developer environment assumptions.
- Known limitations are honest and visible.

## After Alpha

Beta work should focus on crash feedback, undo/redo coverage, clean-machine CI/package validation, renderer/resource stability, migration hardening, and workflow polish.
