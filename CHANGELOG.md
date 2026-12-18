# Changelog

## [Unreleased]

- Hide the factory voice-command prompt on the cluster during CarPlay Siri sessions
  (`suppressSiriPrompt` in `src/scripts/np_style.cfg`). Implemented; not yet verified on the car.
- Repository consolidated around the working implementation (CL-RELEASE-02). The research phase is preserved at tag
  `research-archive-2026-12-17`.

## [0.1.0] — 2026-12-17

First car-verified version (one 2018 Clarity PHEV Touring, firmware 1.F1A2.45).

- Type111 second-screen negotiation with the stock receiver; live Apple Maps on the instrument cluster.
- jmcs firmware guard (prologue bytes checked before patching); key-based parsing of the SETUP reply and stream ID.
- Port 50111 limited to the CarPlay peer; no packet logging, SETUP dumps or decrypted-video debug ports; key material
  wiped after use.
- Cluster decoder threads at display priority; frame-timing log.
- Staged, reversible install; preflight on firmware and jmcs SHA-256; hook verification with automatic restore.
- jmcs-free rendering test with synthetic H.264; offline test suite.
