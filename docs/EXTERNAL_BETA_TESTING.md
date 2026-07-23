# External Beta Testing

Beta is not complete until MiniEngine works for people outside the main development machine.

## Evidence Target

Collect at least three tester records with:

- tester name or handle
- machine name
- Windows version/build
- GPU name
- GPU driver version
- Visual C++ redistributable status
- editor launch result
- sample play result
- Development package result
- packaged runtime launch result
- runtime logs/metrics result
- diagnostics bundle path for any failure

## Commands

Create a blank evidence file:

```powershell
.\tools\write-external-beta-evidence-template.ps1
```

Inspect the evidence:

```powershell
.\tools\inspect-external-beta-evidence.ps1
.\tools\inspect-external-beta-evidence.ps1 -RequireComplete
```

Run tooling smoke on disposable evidence:

```powershell
.\tools\run-external-beta-smoke.ps1
```

## Beta Cut Rule

Do not tag beta while any external tester has a reproducible startup, data-loss, save/load, package, or clean-machine blocker.
