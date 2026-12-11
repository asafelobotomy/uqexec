# Contributing to uQexec

1. Fork the repository and create a branch from `main`.
2. Make your change and add or update tests. Keep files under 400 lines of code.
3. Run the tests:
   `cmake -B build -G Ninja && cmake --build build && ctest --test-dir build && node --test 'tests/**/*.test.mjs'`.
4. Note user-facing changes in `CHANGELOG.md`.
5. Open a pull request describing what changed and why.
