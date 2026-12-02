---
trigger: model_decision
description: Apply when designing, creating, or modifying SourceMedia QML views, controls, panels, overlays, themes, or keyboard/mouse interactions.
---

# UI/UX Standards — Adaptive Cinema Glass

## 1. Design Philosophy
- **Minimal by Default**: Present an uncluttered, distraction-free dark canvas. Floating translucent OSD controls appear smoothly on interaction and auto-hide cleanly during playback.
- **Pro Power on Demand**: Advanced PotPlayer-grade panels (Playlist Drawer, Video/Color/Shaders, Audio/EQ, Subtitles, and `Tab` Live Stats HUD) slide out or toggle cleanly without cluttering the base player.

## 2. Dual Media Identity
- **Cinema Video Mode**: Edge-to-edge GPU video canvas with floating translucent bottom control pill, top title bar (in windowed/hover state), and subtle hover-triggered overlays.
- **Audio / Music Mode**: When playing audio-only media, transition smoothly into a sleek music layout featuring album art backdrop, track metadata, live spectrum/waveform visualization, and quick EQ access.

## 3. Visual Polish & Theme Tokens
- Centralize all visual design tokens (surface colors, accent colors, text opacities, spacing, corner radii, animation durations, typography) in a shared QML theme singleton—avoid hardcoded magic colors/sizes scattered across components.
- Use smooth 60–120fps transitions and subtle translucent frosted surfaces (`MultiEffect` / layered dark glass) that preserve readability while keeping video unobscured.

## 4. Power-User Ergonomics
- **Keyboard-First**: Support intuitive playback shortcuts out of the box (`Space` play/pause, `Left`/`Right` seek, `Up`/`Down` volume, `F` fullscreen, `M` mute, `Tab` live stats HUD, `.`/`,` frame stepping, `[`/`]` or A–B loop controls).
- **Fluid Mouse & Window UX**: Smooth mouse wheel volume/seek behavior, responsive frameless window dragging and edge resizing, Always-on-Top toggle, mini-player / Picture-in-Picture mode, and zero cluttered legacy toolbars.
