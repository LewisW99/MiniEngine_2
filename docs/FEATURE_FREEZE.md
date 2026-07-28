# Feature Freeze

Phase 17 activates `Config/rc-policy.json`.

Allowed categories are defect fixes, diagnostics, documentation, migrations, measured performance regressions, and release engineering. Every change needs a focused regression test or a recorded explanation of why an automated test is impossible.

Validate a proposed RC change:

```powershell
.\tools\validate-rc-change.ps1 -Category defect -RegressionTest "Tests.exe --suite Jobs"
```

For a documentation-only correction:

```powershell
.\tools\validate-rc-change.ps1 -Category documentation -NoTestReason "No executable behavior changed."
```

New features, speculative refactors, API churn, dependency expansion, and unrelated cleanup return the product to pre-RC status. The post-RC product roadmap is the correct destination for those changes.

