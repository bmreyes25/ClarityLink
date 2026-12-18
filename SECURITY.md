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
- Nothing on `/system` is modified; the hook is in memory and a reboot returns the receiver to stock.

## Known environment exposure (outside this project)
Head units modified with Honda Hack typically run adb over Wi-Fi and a world-executable `su`. Anyone on the car's
network can then get root. Restrict or disable adb over Wi-Fi when you are not developing.
