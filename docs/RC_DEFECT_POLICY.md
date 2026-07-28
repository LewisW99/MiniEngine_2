# RC Defect Policy

## Severity

- P0: security boundary bypass, data loss, arbitrary execution, broken rollback, or widespread package/install failure. No RC may ship.
- P1: crash, hang, corruption, inaccessible primary workflow, missing runtime dependency, or reproducible severe regression. No RC may ship.
- P2: significant workflow/visual/performance defect with a viable workaround. The default RC limit is zero; any exception requires explicit written disposition.
- P3: localized polish/documentation issue with no material data, safety, compatibility, or primary-workflow impact. May be deferred with owner and target.

## Candidate gate

`Config/rc-policy.json` is the machine-readable source. Promotion requires:

- zero open P0 and P1 defects;
- P2/P3 counts within the configured policy;
- every fix linked to a focused regression;
- all automated build/test/package/security gates passing;
- required external evidence attached, not described from memory;
- two consecutive candidate evidence sets passing with no intervening release-affecting change.

Feature freeze permits only regression fixes, security hardening, evidence/diagnostic improvements, documentation corrections, and release engineering. Any other change returns the build to pre-candidate status.

