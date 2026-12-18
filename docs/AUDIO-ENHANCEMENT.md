# Factory audio enhancement

Goal: better sound with CarPlay, including use of all eight speakers of the Clarity Touring, without disturbing
alerts, navigation prompts, Siri, calls or steering-wheel controls.

## What is known
- CarPlay audio and the head unit's Android output stage are **stereo**. CarPlay cannot be made to send eight
  discrete channels.
- Tone, fader, balance, speed-sensitive volume and any surround processing are sent as commands to a separate audio
  controller, where the real processing most likely happens. Factory controls are bass, mid, treble, fader and
  balance; no user-facing EQ or crossover beyond that has been found.
- CarPlay stereo **probably already plays through all eight speakers**; this has not been confirmed.

## Plan (easiest and safest first)
1. Baseline listening test: fader and balance sweep with mono and stereo tracks; photograph the sound menu.
2. Factory sound settings and iPhone-side EQ; re-measure.
3. Honda service information for the audio unit and speaker wiring.
4. Passive measurement of the amplifier outputs, car parked.
5. Front speaker and tweeter upgrade with door damping.
6. External DSP at the speaker wires (only after steps 3–4); re-verify alerts, navigation, Siri, calls and wheel controls.
7. Amplifier replacement last, only if it is a separate unit.

Modifying the head unit's audio software is **not** planned: it would need persistent changes, cannot reach the real
processor and could disturb alert arbitration.
