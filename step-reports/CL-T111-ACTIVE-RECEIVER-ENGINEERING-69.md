# CL-T111-ACTIVE-RECEIVER-ENGINEERING-69 — geometry-bearing secondary candidate

## Question → method → observation → conclusion → next action

**Question →** Can ClarityLink implement a meaningful secondary-display
representation from already available protocol and geometry evidence without
assuming Honda must have prewritten Type111 constructor code? Can this improve
the existing native producer while preserving the unresolved JMCS boundary?

**Method →** Re-read the Campaign 68 report, current roadmap and inputs,
Campaigns 66–67, the existing native state/advertisement path, and the existing
Python host display model. Compared the concrete field responsibilities with
the pinned MIB2/RGI source at
[`a76f46935a3047b9b3c1928cd58731a80218fbf7`](https://github.com/luka-dev/mib2q-carplay-rgi/tree/a76f46935a3047b9b3c1928cd58731a80218fbf7),
especially its documented ViewArea/SafeArea and display geometry handling.
Hypothesis: the existing native producer can derive the comparative geometry
shape from its already validated `CLReceiverDisplayGeometry`, with no new
Honda-specific values or parallel abstraction. Added that behavior to the
existing builder/validator and exercised it with a non-full-frame presentation
rectangle on host CoreFoundation and the API17 ARMv7 synthetic-callback path.
No vehicle, installed software, connected phone, private capture, credential,
or receiver internals were accessed.

**Observation →** The builder now emits eight fields in its lab candidate:
`type`, `uuid`, logical `widthPixels`/`heightPixels`, physical
`widthPhysical`/`heightPhysical`, `initialViewArea`, and a one-entry
`viewAreas` array. The ViewArea covers the full logical frame; its nested
`safeArea` is the configured presentation rectangle. For the test geometry
800×480 with presentation rectangle `(80, 40, 640, 400)`, both host and ARM
fixtures observed the exact nested values. The validator reads back and checks
each field, ViewArea count, bounds and nested SafeArea before the existing
primary-preserving advertisement path accepts the descriptor. Retaining array
and dictionary callback tables are required. Existing capability withdrawal,
stale-generation rejection, primary preservation and cleanup checks remain in
the test path.

The first focused run compiled successfully on host and ARM but the ARM fixture
returned a nonzero value after reaching its old 100,000-instruction ceiling.
The last instruction trace showed the test had not reached its completion
sentinel; it was not a descriptor assertion failure. Running the isolated lab
entry with a 1,000,000-instruction bound completed successfully at 145,097
instructions. The test's bounded limit was raised to 500,000, then the full
focused command passed: **4 passed**. Host CoreFoundation ran with ASan/UBSan;
the API17 ARM test compiled strict ARMv7 Thumb code and executed it with the
existing Unicorn callback fixture. This is not the Campaign 67 Android DSO
runtime and does not claim genuine receiver execution.

**Conclusion →** Campaign 69 adds independently authored,
protocol-informed lab functionality within Step 2. It corrects Campaign 68's
overly restrictive conclusion that no further descriptor responsibility was
implementable: Honda need not have preexisting Type111 construction code for
ClarityLink to implement a comparative secondary display structure. Audi/RGI
and the existing ClarityLink host shape influenced the field mapping, but
neither proves Honda wire compatibility. The lab builder remains production
disabled. This does not establish initialized JMCS participation, a supported
publication call site, same-session ownership/authentication, genuine iPhone
acceptance, or vehicle display output. Accepted version remains **0.0.1.16**;
`safeForHonda() == false`.

The Step 3 problem remains distinct. The concrete missing production input is
an authorized, version-matched JMCS boundary that hands the extension the live
session and unchanged primary, supplies accepted capability from that same
session, and allows secondary publication/withdrawal before response
serialization. Campaign 54's bounded review did not identify a publicly
documented boundary for the examined firmware; a separately initialized
process or synthetic callback fixture cannot answer that integration question.
No new Honda artifact was requested because ordinary read-only inventory or
lifecycle data would not expose an authorized development interface.

**Next action →** Keep the new geometry builder as a reusable lab component.
Continue evaluating only legitimate public or authorized integration
boundaries against the existing owner interface; implement its smallest
adapter if a real boundary is available. Production Step 2 needs compatibility
evidence; Step 3 needs initialized JMCS invocation; Step 4 needs genuine
receiver output, preserved Type110, supported secondary withdrawal,
primary-only restoration, and meaningful negative controls. No vehicle
software changes are authorized.

## Changed files and verification

- `src/claritylink-jmcs/native/receiver_display_state.c`: physical geometry,
  ViewArea/SafeArea construction, nested-object retention checks and complete
  geometry validation in the existing lab builder.
- `src/claritylink-jmcs/native/info_augmentation.h`: accurately documents the
  expanded comparative lab profile.
- `tests/jmcs/native/arm_info_harness.c` and
  `tests/jmcs/native/test_info_augmentation.c`: inspect the nested geometry,
  physical dimensions, ownership and non-full-frame aperture.
- `tests/jmcs/native/test_info_augmentation_arm.py`: raises the execution
  budget to 500,000 instructions after the measured 145,097-instruction run.
- Architecture, status, roadmap, report index and evidence index record the
  new implementation and evidence boundary.

Focused verification, with NDK r23c and `CL_NATIVE_REQUIRE_TARGET=1`:

```text
ANDROID_NDK_HOME=... CL_NATIVE_REQUIRE_TARGET=1 \
  .venv/bin/python -m pytest -q \
  tests/jmcs/native/test_info_augmentation.py \
  tests/jmcs/native/test_info_augmentation_arm.py
4 passed
```

The successful host test covers CoreFoundation with ASan/UBSan and host
compilation. The successful ARM test covers strict API17 ARMv7 compilation and
synthetic callback execution in Unicorn. It does not establish the target DSO
runtime, a real JMCS call site, genuine Type111 negotiation, iPhone acceptance,
or physical Honda output. The updated existing API17 ARMv7 companion DSO and
ELF/export contract also build and pass (**1 passed**). The broader native
directory regression passes **14 tests with 2 environment-gated skips**; the
skips are the API17 x86 preload AVD and explicitly bound ARM API17 runtime. A
fresh attempt to boot
the existing API17 ARM AVD stopped before guest start because installed
Android Emulator 37.2.12 reports ARM CPU architecture unsupported by QEMU2 and
the classic engine deprecated; no target runtime test occurred. The broader
repository checks and exact-head hosted workflows are reported after
publication.
