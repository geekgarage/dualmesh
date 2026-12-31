# DualMesh development with Codex

Use [DEVELOPMENT.md](DEVELOPMENT.md) as the shared project guide. Read its license,
build, Linux development and workflow sections before making changes.
Read the current state for the affected subsystem and consult docs/spec.md
before larger design decisions. Use docs/status_history.md for past test results.

If ~/.codex/dualmesh/MEMORY.md exists, read it and the adjacent short-replies.md
for local preferences, then consult relevant notes. Keep machine addresses,
device identities, logs and private notes out of Git.

- Use English for source, comments, commits and documentation. Keep Danish
  translations and paired public pages in sync. Reply in the user's language.
- Follow the MIT and clean-room rules in DEVELOPMENT.md. Implement Meshtastic
  compatibility from docs/meshtastic_protokol.md without copying GPL code,
  protobuf files or generated sources.
- Keep changes small. Follow the build and host checks in
  .github/workflows/build-check.yml for firmware changes. Check firmware.bin
  against the 3,735,552-byte Launcher partition limit before installation.
- Use the RFC 2217 bridge for diagnostics only. Never flash over the bridge
  or write to Launcher partitions. Obtain the user's confirmation after
  testing a build on the T-Deck before tagging or releasing firmware.
- Update CHANGELOG.md for user-visible changes. Follow the Git and issue
  workflow in DEVELOPMENT.md. Get approval before posting issue replies.
