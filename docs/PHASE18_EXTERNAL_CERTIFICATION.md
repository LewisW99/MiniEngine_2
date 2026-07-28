# Phase 18 External Certification

Phase 18 is not complete merely because local builds pass. It closes only after
real evidence is captured on the required clean VM, machine classes, GPU
vendors, soak/stress missions, signing environment, and beta roles.

## Create a build-bound evidence workspace

From the repository root in PowerShell:

```powershell
.\tools\new-rc-external-evidence.ps1 `
  -PackageRoot C:\path\to\ShippingPackage `
  -OutputDirectory C:\path\to\rc-evidence
```

This reads the package manifest, records its build ID and SHA-256, and creates
all certification records as `pending`. Store logs, screenshots, reports, and
signed-verification output beneath that evidence directory. For each completed
mission, set the record to `passed`, identify the operator and machine, record a
UTC completion time, and add relative artifact paths with SHA-256 hashes.

## Validate without making a release claim

```powershell
.\tools\validate-rc-external-evidence.ps1 `
  -EvidenceRoot C:\path\to\rc-evidence `
  -PackageRoot C:\path\to\ShippingPackage
```

Use `-RequireComplete` only at the final certification gate. The validator
rejects a mismatched build ID or package-manifest hash, synthetic evidence,
absolute or escaping artifact paths, missing artifacts, hash mismatches, and
passed records without operator/machine metadata. It also enforces the
eight-hour, 100-cycle, hardware-class, GPU-vendor, beta-role, and production
signature requirements.

`record-rc-candidate.ps1` and `run-rc-signoff.ps1` require a passing validation
report in addition to the legacy checked-in checklist. This prevents changing
the word `pending` to `passed` from certifying a build.

The checked-in `Config/rc-external-evidence.json` intentionally remains pending.
Generated evidence belongs outside source control or under the ignored
`Build/ExternalEvidence/` workspace.
