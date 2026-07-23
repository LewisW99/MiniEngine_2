# QA Workflow

MiniEngine now has a no-launch QA path for release hardening. These checks build and inspect files, but do not start the editor or run a packaged game.

## Fast Build-Only Check

```powershell
.\tools\verify-debug-x64.ps1 -DemoOnly
```

The more direct editor/runtime build entry point is:

```powershell
.\tools\build-editor-x64.ps1
```

If `Demo.exe` or compiler helper processes are locked:

```powershell
.\tools\verify-debug-x64.ps1 -Clean -DemoOnly
```

## Full No-Launch QA Pass

```powershell
.\tools\qa-release.ps1 -Clean
```

This runs:

- Demo plus Engine build.
- Migration smoke for legacy project metadata.
- Sample project package smoke build.
- Project/scene/prefab JSON validation.
- Asset metadata validation.
- Serialization migration fixture report.
- Packaging preflight.
- Clean-machine package audit.
- Runtime/editor boundary smoke.
- Renderer beta smoke.
- Lua beta UX smoke.
- Onboarding/template smoke.
- Release readiness checks.
- Static performance/package baseline capture.

To skip the build and only validate data/docs/preflight plus the static baseline capture:

```powershell
.\tools\qa-release.ps1 -SkipBuild
```

## Individual Checks

Project and scene data:

```powershell
.\tools\validate-project-data.ps1 -ProjectRoots .\Samples\RetroPSXVerticalSlice
```

Asset metadata:

```powershell
.\tools\validate-assets.ps1 -ProjectRoots .\Samples\RetroPSXVerticalSlice
```

Asset reimport, repair, and full asset audit:

```powershell
.\tools\reimport-assets.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
.\tools\repair-asset-references.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
.\tools\audit-assets.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
.\tools\run-asset-pipeline-smoke.ps1
```

Editor undo/recovery serialization smoke:

```powershell
.\tools\run-editor-history-smoke.ps1
```

Serialization migration fixtures:

```powershell
.\tools\run-migration-fixtures.ps1
```

Runtime/editor boundary audit and smoke:

```powershell
.\tools\audit-runtime-boundary.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
.\tools\run-runtime-boundary-smoke.ps1
```

Renderer beta audit and smoke:

```powershell
.\tools\audit-renderer-beta.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
.\tools\run-renderer-beta-smoke.ps1
```

Lua beta UX audit, API reference generation, and smoke:

```powershell
.\tools\generate-lua-api-reference.ps1
.\tools\audit-lua-beta-ux.ps1
.\tools\run-lua-beta-smoke.ps1
```

Onboarding/template validation and smoke:

```powershell
.\tools\validate-project-templates.ps1
.\tools\write-onboarding-status.ps1 -ProjectPath .\Path\To\GuidedProject\GuidedProject.meproj
.\tools\run-onboarding-template-smoke.ps1
```

Packaging preflight:

```powershell
.\tools\package-preflight.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
```

Package smoke:

```powershell
.\tools\package-smoke.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj -CleanPackage
```

Clean-machine package audit:

```powershell
.\tools\package-clean-machine-audit.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
```

Release readiness:

```powershell
.\tools\release-readiness.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
```

Baseline capture:

```powershell
.\tools\capture-performance-baseline.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
```

Runtime metrics summary and performance comparison:

```powershell
.\tools\summarize-runtime-metrics.ps1 -RuntimeMetricsPath .\Samples\RetroPSXVerticalSlice\PackagedBuild\Logs\runtime_metrics.json
.\tools\compare-performance-captures.ps1 -BaselinePath .\Build\Reports\baseline-runtime-summary.json -CandidatePath .\Build\Reports\candidate-runtime-summary.json
.\tools\run-performance-beta-smoke.ps1
```

Sample/template beta audit:

```powershell
.\tools\run-sample-template-smoke.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
```

Beta docs, release operations, and external evidence smokes:

```powershell
.\tools\run-docs-beta-smoke.ps1
.\tools\run-beta-release-ops-smoke.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
.\tools\run-external-beta-smoke.ps1
```

RC smoke plan, build-project smoke, and RC10 candidate:

```powershell
.\tools\write-rc-smoke-plan.ps1
.\tools\run-rc-build-project-smoke.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
.\tools\write-rc-manual-smoke-evidence-template.ps1
.\tools\record-rc-manual-smoke.ps1 -CheckId rc9_editor_launch -Passed -Notes "Reached editor shell."
.\tools\rc10-candidate.ps1
.\tools\rc10-candidate.ps1 -RequireManualSmoke
```

Regression suite:

```powershell
.\tools\run-regression-suite.ps1
```

Focused feature serialization check:

```powershell
.\x64\Debug\Tests.exe --suite Serialization
```

Focused scripting check:

```powershell
.\x64\Debug\Tests.exe --suite Scripting
```

Profiled or focused regression suite:

```powershell
.\tools\run-regression-suite.ps1 -Profile smoke
.\tools\run-regression-suite.ps1 -Suite ECS,Jobs
.\tools\run-regression-suite.ps1 -Profile core -SuiteTimeoutSeconds 180
```

Machine tuning command:

```powershell
.\x64\Debug\Tests.exe --machine-tune --config .\engine.cfg --report .\Build\Reports\machine-tuning.json --force
```

Machine tuning smoke command:

```powershell
.\tools\run-machine-tuning-smoke.ps1
```

No-benchmark tuning plan:

```powershell
.\tools\write-machine-tuning-plan.ps1 -Mode standard
```

Machine profile inspection:

```powershell
.\tools\inspect-engine-config.ps1 -ConfigPath .\engine.cfg
```

Alpha readiness report:

```powershell
.\tools\alpha-readiness.ps1
```

Manual alpha QA evidence template:

```powershell
.\tools\write-alpha-manual-qa-template.ps1
```

Manual alpha QA check list and generated checklist:

```powershell
.\tools\start-alpha-manual-qa-session.ps1 -Tester "Your name" -Machine "Windows PC" -Build "0.1.0-alpha Debug x64"
.\tools\list-alpha-manual-checks.ps1
.\tools\write-alpha-manual-checklist.ps1
.\tools\run-alpha-manual-checklist-smoke.ps1
```

Manual alpha QA evidence record, status, and inspection:

```powershell
.\tools\record-alpha-manual-check.ps1 -CheckId editor_launch -Passed -Notes "Reached editor shell on Debug x64." -CreateIfMissing
.\tools\show-alpha-manual-qa-status.ps1
.\tools\inspect-alpha-manual-qa.ps1
.\tools\inspect-alpha-manual-qa.ps1 -RequireComplete
```

Manual alpha QA tooling smoke:

```powershell
.\tools\run-alpha-manual-qa-smoke.ps1
.\tools\run-alpha-manual-session-smoke.ps1
```

Clean-machine evidence inspection:

```powershell
.\tools\inspect-clean-machine-evidence.ps1
.\tools\inspect-clean-machine-evidence.ps1 -RequireComplete
```

Alpha certification evidence summary, pack, and smoke:

```powershell
.\tools\summarize-alpha-evidence.ps1
.\tools\write-alpha-evidence-pack.ps1
.\tools\run-alpha-certification-smoke.ps1
```

Roadmap closeout, manual runbook, and beta handoff:

```powershell
.\tools\write-alpha-qa-runbook.ps1
.\tools\audit-roadmap-completion.ps1
.\tools\write-beta-roadmap-input.ps1
.\tools\run-roadmap-closeout-smoke.ps1
```

Alpha evidence freeze and diagnostics:

```powershell
.\tools\freeze-alpha-evidence.ps1 -ManualPassConfirmed
.\tools\collect-diagnostics.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
.\tools\run-diagnostics-smoke.ps1
```

Alpha release candidate report:

```powershell
.\tools\alpha-release-candidate.ps1
.\tools\alpha-release-candidate.ps1 -RequireManual
```

Roadmap/status audit:

```powershell
.\tools\audit-roadmap-status.ps1
```

Script path inspection:

```powershell
.\tools\inspect-script-paths.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
```

Asset move plan and smoke:

```powershell
.\tools\plan-asset-move.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj -SourcePath Assets\Scripts\SpinAndSave.lua -DestinationPath Assets\Scripts\Gameplay\SpinAndSaveMoved.lua
.\tools\run-asset-move-smoke.ps1 -ProjectPath .\Samples\RetroPSXVerticalSlice\RetroPSXVerticalSlice.meproj
```

## How To Read Results

- Errors fail the command and should block release.
- Warnings are allowed when they describe known conditions, such as a package folder not existing yet or a short runtime capture that was not intended as beta evidence.
- The standard scripts intentionally do not launch `Tests.exe` or packaged `Game.exe`; package smoke only launches the runtime when `-Launch` is supplied.
- `Tests.exe --machine-tune` is a targeted benchmark/config path, separate from the normal regression suite. It intentionally runs longer because it measures allocator throughput, job worker scaling, transform updates, visibility-style culling, and draw-batch sorting before writing schema-versioned `engine.cfg`. Use `--mode quick` or `tools/run-machine-tuning-smoke.ps1` for real-command QA without touching the active local config.
- `Tests.exe --machine-tune --dry-run` and `tools/write-machine-tuning-plan.ps1` describe the workload and output files without running benchmark probes.
- `tools/inspect-engine-config.ps1` validates the machine profile schema, allocator sizing, worker count, fallback state, and optional tuning report shape.
- `tools/inspect-script-paths.ps1` validates scene Lua references and fails new top-level `Scripts/...` references; canonical scripts live under `Assets/Scripts`.
- `tools/plan-asset-move.ps1` previews asset/reference rewrites, while `tools/run-asset-move-smoke.ps1` proves the move pipeline on a disposable project copy.
- `tools/reimport-assets.ps1` refreshes `.meta` import-cache fields plus ignored `.mini/cache/imports` artifacts.
- `tools/repair-asset-references.ps1` repairs missing scene/prefab asset paths when GUID metadata can resolve the moved asset.
- `tools/audit-assets.ps1` runs asset metadata/cache validation, scene/prefab reference validation, and Lua path canonicalization in one report.
- `tools/run-asset-pipeline-smoke.ps1` proves model, texture, audio, and Lua metadata/reference coverage on disposable data.
- `tools/run-editor-history-smoke.ps1` proves the editor history/recovery snapshot JSON contract on disposable data.
- `tools/run-migration-fixtures.ps1` writes the B5 migration fixture report for legacy scenes/projects/prefabs, asset GUID fallback, entity reference remaps, and unknown component warnings.
- `tools/audit-runtime-boundary.ps1` checks B6 runtime/editor separation constraints in source and package output.
- `tools/run-runtime-boundary-smoke.ps1` proves the runtime-boundary audit on a disposable Release-shaped package.
- `tools/audit-renderer-beta.ps1` checks B7 renderer stats, debug live GL counters, GPU timing fallback hooks, Retro PSX profile ownership, and overlay separation contracts.
- `tools/run-renderer-beta-smoke.ps1` proves the renderer beta audit on the sample without launching the editor.
- `tools/generate-lua-api-reference.ps1` regenerates `docs/LUA_API_REFERENCE.md` from the editor API registry.
- `tools/audit-lua-beta-ux.ps1` checks B8 grouped script errors, template variants, explicit reload messaging, and runtime API registration.
- `tools/run-lua-beta-smoke.ps1` proves Lua API generation plus the B8 UX audit without launching Lua benchmarks or tests.
- `tools/validate-project-templates.ps1` validates beta project-template metadata, picker fields, docs links, starter script references, checklist targets, and troubleshooting links.
- `tools/write-onboarding-status.ps1` writes a reactive next-step JSON/Markdown report for a project.
- `tools/run-onboarding-template-smoke.ps1` proves the guided onboarding/template/status contract on disposable reports.
- `tools/summarize-runtime-metrics.ps1` turns packaged `runtime_metrics.json` into JSON/Markdown performance evidence with memory counters when available.
- `tools/compare-performance-captures.ps1` compares runtime summaries or static baselines and writes a regression report.
- `tools/run-performance-beta-smoke.ps1` proves the B9 performance report path on disposable captures.
- `tools/audit-sample-beta.ps1` checks imported model/texture/audio coverage, Lua objective logic, runtime UI, audio feedback, package profile metadata, and sample capture notes.
- `tools/run-sample-template-smoke.ps1` validates templates and runs the sample beta audit without launching the editor.
- `tools/audit-docs-beta.ps1` checks the B11 beta tutorial and troubleshooting page set.
- `tools/run-docs-beta-smoke.ps1` proves the docs audit on current docs.
- `tools/audit-beta-release-ops.ps1` checks B12 CI/release workflow shape and release archive docs.
- `tools/beta-release-candidate.ps1` writes the beta candidate report.
- `tools/run-beta-release-ops-smoke.ps1` proves the beta release-ops audit and candidate command.
- `tools/write-external-beta-evidence-template.ps1` creates the B13 tester evidence file.
- `tools/inspect-external-beta-evidence.ps1` validates external tester evidence and can require completion.
- `tools/write-beta-evidence-pack.ps1` creates a generated beta evidence pack manifest.
- `tools/run-external-beta-smoke.ps1` proves the B13 external evidence flow on disposable data.
- `tools/start-alpha-manual-qa-session.ps1` stores tester, machine, build, and evidence defaults for a manual pass.
- `tools/record-alpha-manual-check.ps1` records real manual alpha checks with required notes, while `tools/inspect-alpha-manual-qa.ps1` validates the evidence file.
- `tools/show-alpha-manual-qa-status.ps1` writes pass/fail/remaining status reports after or during a manual pass.
- `tools/list-alpha-manual-checks.ps1` shows every manual check, and `tools/write-alpha-manual-checklist.ps1` writes a step-by-step Markdown checklist.
- `tools/run-alpha-manual-checklist-smoke.ps1` proves checklist generation and status updates on disposable evidence only.
- `tools/run-alpha-manual-session-smoke.ps1` proves session start, record, and status behavior on disposable evidence only.
- `tools/run-alpha-manual-qa-smoke.ps1` proves the evidence tooling on disposable data only; it is not release evidence.
- `tools/inspect-clean-machine-evidence.ps1` focuses on package/runtime/clean-machine proof and can fail strict certification with `-RequireComplete`.
- `tools/summarize-alpha-evidence.ps1` and `tools/write-alpha-evidence-pack.ps1` create review artifacts under ignored `Build/Reports` paths.
- `tools/write-alpha-qa-runbook.ps1` creates the ordered manual alpha runbook from the same stable check catalog as the checklist/status tools.
- `tools/audit-roadmap-completion.ps1` writes the M1-M120 roadmap completion report and can require strict alpha readiness with `-RequireAlphaReady`.
- `tools/write-beta-roadmap-input.ps1` writes the post-alpha beta planning input reports under `Build/Reports`.
- `tools/run-roadmap-closeout-smoke.ps1` proves the final closeout reports on disposable paths.
- `tools/freeze-alpha-evidence.ps1 -ManualPassConfirmed` turns the confirmed 9/9 manual pass into refreshed alpha candidate, evidence pack, beta input, roadmap completion, and diagnostic bundle reports.
- `tools/collect-diagnostics.ps1` gathers version, project, package, logs, metrics, diagnostic events, package validation, selected reports, machine summary, and git status into one triage folder.
- `tools/write-rc-install-manifest.ps1` writes the RC package install manifest and update feed.
- `tools/verify-rc-install-update.ps1` validates install/update metadata and package file hashes before smoke testing.
- `tools/write-rc-smoke-plan.ps1` writes the RC9/RC10 smoke checklist in JSON and Markdown.
- `tools/run-rc-build-project-smoke.ps1` proves the Build Project package path, package audits, and install/update metadata without launching the runtime.
- `tools/write-rc-manual-smoke-evidence-template.ps1` creates the manual RC smoke evidence file from the smoke plan.
- `tools/record-rc-manual-smoke.ps1` records each manual RC smoke result and marks the evidence complete once every manual check has passed.
- `tools/rc10-candidate.ps1` aggregates beta gate, RC smoke, install/update validation, and optional manual smoke evidence into the RC10 verdict.
- `Demo.exe --simulate-crash-report` verifies local crash report generation without intentionally crashing the editor.
- `tools/run-diagnostics-smoke.ps1` proves diagnostic bundle generation on disposable package logs.
- `tools/run-alpha-certification-smoke.ps1` proves the strict candidate path can pass with disposable complete evidence; it is not release evidence.
- `tools/alpha-release-candidate.ps1` writes the public-alpha verdict; `-RequireManual` fails until every manual alpha check is recorded as passed.
- Regression reports are written to `Build/Reports/regression-suite.json` by the wrapper and full clean verification path.
- Isolated wrapper runs also write per-suite stdout/stderr and child JSON reports under `Build/Reports/`.
- The serialization suite includes the scene version 2 editor-feature contract for expanded lights/materials, static lighting flags, environment, post-process volume, particle effect, visual-script metadata, scene persistence, real lightmap atlas/manifest output, and persistent scene transition restoration.
- The scripting suite includes Lua isolation plus visual graph validation/execution for event-driven JSON graphs.

## What These Checks Do Not Prove

- They do not prove the editor UI renders correctly.
- They do not prove play mode behavior.
- They do not replace manual sample playthroughs before a public binary release.
- They do not replace future CI.
