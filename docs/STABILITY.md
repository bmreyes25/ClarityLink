# Stability and reliability

## Measured (2026-12-17, one car)

| Test | Result |
|---|---|
| Synthetic clip, IDR every 1 s, 3 reference frames | 61 hitches (>50 ms) per minute even without CarPlay: the decoder held ~3 frames and flushed them at each IDR |
| CarPlay-like clip (1 reference frame, IDR every 10 s), no CarPlay | 7 hitches (one per IDR), worst 75 ms, none over 100 ms, 30.1 fps |
| Same clip with CarPlay on the center screen, normal priority | 22 hitches, worst 165 ms |
| Same, decoder threads at display priority (current) | 14 hitches, worst 71 ms, none over 100 ms |
| Live Apple Maps | 1,800+ frames at 23–34 fps; the iPhone sends frames only when the map changes, so gaps include idle time |

The module logs frame gaps every 300 frames; `eval/analyze_log.py` summarises them.

## Open items

- Long-drive soak with the map active: jmcs restarts, decoder errors, memory, heat.
- Real-map smoothness judged by eye while driving (turns, pans).
- Reconnects: cable unplug and replug, iPhone lock and sleep, calls during navigation, repeated Siri sessions.
- Recovery evidence on the car:
  - **Rehearsed:** module uninstall plus a power cycle.
  - **Not yet observed:** a real reboot returning jmcs to stock, `restore_stock.sh`, and the USB recovery stick.
- Behaviour when the cluster leaves the nav page for long periods while the stream continues.

## Known operating facts (this head unit)

- `adb reboot` boots with a blank center screen; power-cycle the car instead.
- A short car off and on is often only standby. A real reboot needs the car off and locked for about 10 minutes;
  check `/proc/uptime`. A new or updated module only loads on a real boot.
