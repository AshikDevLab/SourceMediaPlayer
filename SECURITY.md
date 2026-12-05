# Security Policy

## Reporting a Vulnerability

Please **do not** open a public GitHub issue for suspected security vulnerabilities (such as crafted media/demuxer crashes, command injection via URLs/paths, or privilege/sandbox escapes).

Instead, report vulnerabilities privately via GitHub **Private Vulnerability Reporting** ("Report a vulnerability" under the repository's **Security** tab) or email **AISDevLab@protonmail.com** with:
- A clear description of the issue and affected version (e.g., `v1.0.0`)
- Reproduction steps or a minimal proof-of-concept sample
- Impact assessment (OS, platform, or codec scope)

We aim to acknowledge reports within **72 hours** and coordinate a fix before public disclosure.

## Security & Privacy Model

- **Local-First & Zero Telemetry**: All watch history, library indexing, bookmarks, settings, and thumbnails stay strictly local under standard OS config/data/cache paths (`QStandardPaths`).
- **Network Access Is Strictly User-Initiated**: Outbound network requests only happen when you explicitly open a network URL, run **Fetch Qualities / Install / Update `yt-dlp`**, or perform an **Online Subtitle Lookup**.
- **Official Binary Downloads**: Managed `yt-dlp` updates are downloaded over HTTPS (`NoLessSafeRedirectPolicy`) directly from `https://github.com/yt-dlp/yt-dlp/releases/latest/download/`.
- **Isolated Playback Config**: `libmpv` runs with `config=no` so third-party global `mpv.conf` hooks cannot unexpectedly hijack behavior unless explicitly placed in SourceMediaPlayer's user `scripts/` directory.
