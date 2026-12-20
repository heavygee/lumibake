## Summary

<!-- What changed and why. -->

## Linked issue

Fixes #

## How to verify

- [ ] `cmake -S . -B build -DLUMIBAKE_BUILD_BAKER=OFF && cmake --build build && ctest --test-dir build --output-on-failure`
- [ ] `shellcheck --severity=warning bin/lumibake scripts/build.sh scripts/owasp-gate.sh scripts/metronome-run.sh`
- [ ] `bash scripts/owasp-gate.sh --self-test && bash scripts/owasp-gate.sh`
- [ ] Docs updated if the user-facing CLI changed

## Risk / blast radius

<!-- Local bake host only, or published MP4s too? -->
