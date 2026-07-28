# RC Defect Ledger

The machine-readable ledger is `Config/rc-defects.json`. The checked-in ledger starts empty deliberately and must not be interpreted as proof that the product has no defects.

Before candidate promotion:

1. Import findings from current automated reports.
2. Add clean-machine, manual smoke, soak, GPU, installer, signing, and external-beta findings.
3. Assign P0–P3 severity using `docs/RC_DEFECT_POLICY.md`.
4. Link every closed defect to its regression and candidate build ID.
5. Publish the disposition of every open P2.

The sign-off gate requires zero open P0, P1, and P2 under the current policy.

