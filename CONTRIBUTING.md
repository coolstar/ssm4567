# Contributing

1. Preserve upstream CoolStar/Microsoft attribution and Apache-2.0/MS-PL terms.
2. Build Release x64 with an official matching MSVC/SDK/WDK setup; no global warning suppression or swapping the kernel toolset for an app compiler.
3. Run the UID parser test. If changing ACPI parsing, include real sanitized response evidence where available; do not adjust mocks to hide an unsupported assumption.
4. Keep bounds/UID0-or-1 checks, I/O timeouts and safe error cleanup. Do not raise default gain/boost as a guess.
5. Never wait, access I2C or write registry from a DISPATCH callback. Keep power references balanced and review PnP/resource-rebalance lifetime.
6. Changes to INF/SYS invalidate old catalogs/signatures. Rebuild and revalidate the entire package.
7. Separate compile/INF validation, own test-signing, Microsoft production signing, device-start success, audible-output confirmation and full power/audio regression in reports.
8. Do not commit secrets, signed development certificates, old vendor drivers, UU scripts/targets or raw machine logs. Use sanitized summaries.

Before installing a changed kernel driver, establish a tested recovery path and get the target operator's informed permission. Never deploy via CI to a local/remote machine.
