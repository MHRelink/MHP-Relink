# Coverage

Coverage is specific to the instrumented test build and the paths those tests execute. It does not establish whole-project or hardware coverage. Generated game code and local build outputs remain outside the source snapshot.

The native CMake configuration exposes the `PSPRECOMP_COVERAGE` option. The root Makefile contains `coverage`, `coverage-tools` and `project-coverage` recipes; see their prerequisites before running them. Coverage files and reports belong under ignored `out/`.

Report the tested revision and environment. Keep unmeasured sources and manual/device gaps explicit; do not represent a partial report as whole-application coverage.
