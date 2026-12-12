# Attribution and modifications

Original project: **SSM4567 Windows amplifier driver by CoolStar**. The source includes Microsoft driver-sample portions. See `LICENSE.txt` and `licenses/Apache-2.0.txt`; retain original copyright, patent, trademark and attribution notices.

This is a community-modified source snapshot based on upstream commit `8bb6d0e6145468d9f5aaea0135a1cf40ff9898d9`. Changes include ACPI UID bounds/4-or-8-byte integer validation, resource and I/O failure handling, power/callback synchronization, bounded diagnostics, an administrator-only read-state interface, atomic SPB register reads, and x64 build/version settings. Detailed history: `docs/CHANGELOG.md`.

Supplemental build/test/documentation files in this snapshot are supplied under the Apache License, Version 2.0, unless they state otherwise. This does not relicense original Microsoft MS-PL source portions or remove any upstream license requirements. The original mixed-license notices remain controlling for those portions.

The modified project is **not** an official CoolStar, Microsoft, HP, Google or Analog Devices product/release, and does not claim their endorsement. It is provided AS IS, without warranty. Only one-device audible-output testing has been reported; noise and full regression testing remain incomplete.
