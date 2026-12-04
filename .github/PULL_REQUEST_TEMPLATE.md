## Summary

- What does this PR change and why?

## Checklist

- [ ] Followed strict layer separation (`engine/`, `media/`, `library/`, `app/`, `qml/`).
- [ ] Preserved RAII wrappers for all C handles (`libmpv`, `FFmpeg`, `SQLite`).
- [ ] Configured and built cleanly with `-Wall -Wextra -Wpedantic` (0 warnings).
- [ ] Passed all `ctest --test-dir build --output-on-failure` tests (and added tests for new logic).
