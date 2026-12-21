# Input-order/focus revision validation

The revision fixes the two Codex review findings (release ordering and pending
SDL keys crossing focus loss/regain), plus held-key quarantine, artificial
release edges and release-driven short-confirm/dialogue behavior.

- 19 host-input groups pass with the real SDL backend and configuration,
  selection, textbox and movie consumers.
- The same groups pass with AddressSanitizer/UndefinedBehaviorSanitizer.
  LeakSanitizer alone was disabled because of the ptrace execution host.
- Three canonical-startup checks and all three existing focus/normal-exit
  scheduler cases pass.
- Seven settings/save/load/history BMP fixtures match upstream base
  `a6dd8421c54dc4dd8f83faad5d3c2e8afa45d9d6` byte for byte.
- GCCE 3.4.3 and the S60 FP1 SDK compile all 54 application C units, rebuild the
  four customized SDL units and relink the ARMV5 application.
- The local 1.1.4 SISX has UID `0xE93C60A3`; all 18 payloads pass the package audit.
  The 17 non-EXE payloads match the original 1.1.2 installer byte for byte.
- Generated SDL compile inputs match the checked-in corresponding sources.
  The incremental native patch also replays byte-identically.

The PR retains upstream version metadata. Local package 1.1.4 differs only in
package/log version labeling. Device acceptance on the maintainer's E63 is
separate from the host regressions and ARM build/package checks.
