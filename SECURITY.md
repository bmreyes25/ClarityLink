# Security and privacy

## Reporting
Report security problems privately through GitHub's **Report a vulnerability** (Security tab). Do not open a public
issue for them.

## Never post publicly
- `cp_info_orig.bin` / `cp_info_override.bin` (they contain the head unit's MAC address, device ID and Bluetooth IDs).
- Head-unit logs (`cp_p2.log`, `cluster111.log`) without reviewing them first, your head unit's IP address, VIN,
  serial numbers or firmware dumps.
- Your module signing key (`$CLARITYLINK_PRIVATE_DIR/module.keystore`).

## Design properties
- The hook never logs packet contents, never dumps session plists and opens no debug ports for decrypted video.
- The Type111 data port (50111) accepts only the peer address of the active CarPlay control connection.
- The decoded stream socket (`@cp_s111`) accepts only root and the factory cluster app's user ID.
- Derived keys are wiped after use; the captured session key is wiped when the control connection closes.
- On `/system` only `/system/bin/jmcs` changes, and only with boot persistence installed: it becomes a small launcher
  and the stock binary is kept, hash-verified, as `jmcs.stock` (`restore_stock.sh --remove-persistence` undoes it).
  Without persistence the hook is in memory and a reboot returns the receiver to stock.

## Publication gate
Every pull request, push to `main` and `v*` tag runs `tests/check_publication.py` in CI (`public-safety`, a required
check on `main`). It blocks binaries and firmware, keys and tokens, VIN-like identifiers, local account paths, private
IP and MAC addresses, mounted-volume paths, restricted research folders, and values known to have leaked before
(stored only as SHA-256 hashes). It also scans the commit messages a pull request adds. Run it locally with
`python3 -I tests/check_publication.py` (add `--self-test` to prove every rule fires).

Early history (December 2026) contains a local account name and a private LAN address. Both were reviewed and accepted
as low risk; history and release tags are preserved rather than rewritten.

## Known environment exposure (outside this project)
Head units modified with Honda Hack typically run adb over Wi-Fi and a world-executable `su`. Anyone on the car's
network can then get root. Restrict or disable adb over Wi-Fi when you are not developing.
