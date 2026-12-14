# Contributing

Bug reports, documentation improvements, compatibility notes and focused code changes are welcome. Describe the exact profile, revision, platform, reproduction steps and observed result.

## Checks

- Run the relevant CMake/CTest profile suites and Python tests described in [`docs/TESTING.md`](docs/TESTING.md).
- Add a regression test for behavior changes when a synthetic input can exercise it.
- Keep local game data, generated code, personal paths, saves, device addresses and signing material out of commits.
- Preserve the main license and profile-specific third-party notices when moving or changing source files.
- Report manual-only validation and untested platforms plainly.

Use a focused branch and pull request. Review the complete diff and every staged file before publishing; repository source licenses do not grant rights to commercial game content.
