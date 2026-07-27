# Performance benchmark suite

The eight versioned scenario files define deterministic seeds, warm-up frames, sample frames, and bounded workloads for draw/material, transform, lighting/shadow, particle/transparent, streaming, physics, scripting/graph, and combined testing.

Run `tools/validate-performance-scenarios.ps1` before a capture. Store generated machine results under `Build/Reports` (ignored), compare them with `tools/compare-performance-captures.ps1`, and attach reviewed evidence to a release candidate. Never populate the reference matrix with estimated or fabricated numbers: low-end, mainstream, and high-end results require runs on the named hardware.
