# Security and support scope

This is experimental kernel-mode code. No formal security audit, HLK certification, Driver Verifier qualification or HVCI qualification is claimed. One successful audible-output test is not a safety or production-readiness guarantee.

## Boundaries

- Only compatible Chell SSM4567 hardware; not a universal audio driver.
- Keep the existing lawful, compatible audio/DSP stack. Do not patch its licensing.
- Diagnostic IOCTL is read-only, fixed-size and SYSTEM/administrator scoped. It may wake the device through its power-managed queue.
- Do not add arbitrary memory/port/physical-address access, user-controlled register writes or unbounded kernel paths.
- No private keys, PFX, certificate passwords, remote credentials/IDs, private machine logs or third-party driver backups belong in this repository or Actions artifacts.
- No automatic protection disabling, BCD/testsigning changes, trust-store imports, deployment or restarts in build/CI scripts.
- Do not use vulnerable-driver loaders or other signing/protection bypasses.

## Reports

There is no dedicated private security-contact address in this source snapshot. Fork maintainers should configure GitHub private vulnerability reporting before inviting sensitive reports. Do not publish credentials, raw kernel memory or private device logs in issues. For normal compatibility reports, include only sanitized model/OS/build, driver version, signature classification and symptoms.

If there is persistent noise, popping, overheating or failed shutdown, stop playback, disable the new amplifier driver and use the prearranged rollback path. Do not keep retrying at increasing gain.
