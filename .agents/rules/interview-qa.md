---
trigger: always_on
description: Generate technical interview questions and clear answers grounded in actual architectural and code decisions as the project progresses.
---

# Technical Interview Q&A Rule

- **When to Generate**: After completing each milestone, core module, or major architectural/engineering decision (e.g., `libmpv` OpenGL FBO rendering, thread marshaling, C++20 RAII wrappers, FFmpeg async workers, SQLite persistence, QML architecture, CMake/cross-platform setup).
- **Where to Save**: Maintain a structured, living study guide in `docs/INTERVIEW_QA.md`, organized by milestone and module (following the discuss-before-acting rule before creating or updating files).
- **Format per Q&A**:
  - **Question**: Realistic senior/staff-engineer interview question grounded in the actual repo design.
  - **Concise Answer**: A clear 20–30 second spoken explanation suitable for an interview.
  - **Deep-Dive & Trade-offs**: The exact mechanism implemented in our codebase, alternatives considered, and why our chosen solution is strongest.
  - **Relevant Files & Concepts**: Direct pointers to the project files and C++/Qt/media concepts involved.
