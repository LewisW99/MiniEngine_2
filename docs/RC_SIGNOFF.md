# Release-Candidate Sign-off

## Candidate record

After producing a Shipping package and current evidence:

```powershell
.\tools\record-rc-candidate.ps1 `
  -CandidateName 0.9.0-rc.1 `
  -PackageRoot .\Samples\RuntimeGameplayAcceptance\PackagedBuild
```

The record binds the package build ID, source revision, complete dirty-worktree fingerprint, automated report results, external evidence status, and open defect counts. A candidate does not pass merely because it was recorded.

## External evidence

Copy `Config/rc-external-evidence.json` into the release evidence workspace, bind it to the exact package `buildId`, and attach paths to preserved evidence. Change an item from `pending` to `passed` only after the work was actually performed.

Required external items include clean checkout/VM, production signing, three hardware classes, NVIDIA/AMD/Intel captures, eight-hour and 100-cycle runs, two beta roles, manual editor smoke, and device recovery/resize/fullscreen.

## Two-candidate rule

```powershell
.\tools\verify-two-rc-candidates.ps1
```

The latest two distinct candidate records must each have passed their complete gate. A late blocker or code change requires a new candidate pair.

## Aggregate sign-off

```powershell
.\tools\run-rc-signoff.ps1
```

For an honest local status report before external certification:

```powershell
.\tools\verify-two-rc-candidates.ps1 -AllowBlocked
.\tools\run-rc-signoff.ps1 -AllowBlocked
```

`-AllowBlocked` writes the report but never changes a failed gate into a pass.

## Current status

Automated implementation can complete inside the repository. Production signing, clean-machine certification, GPU/reference-machine captures, long soak, manual smoke, and external beta remain human/external release work until matching evidence is attached.

