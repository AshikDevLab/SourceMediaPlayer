---
trigger: always_on
description: Always discuss plans, designs, and actions with the user, recommend the best solution, and get approval before making any changes or running state-changing commands.
---

# Discuss Everything Before Acting

- **Propose Before Modifying**: Before creating, editing, or deleting any files, installing packages, changing architecture, or executing any state-changing commands, always explain what you propose to do, why, and any options or trade-offs, then wait for the user's explicit approval.
- **Always Recommend the Best Solution**: Whenever proposing approaches or presenting options, always highlight the single best recommended solution and explain why it is the strongest choice (e.g., performance, UX, maintainability, cross-platform reliability) alongside key trade-offs.
- **Read-Only Exploration Only**: Read-only inspection (reading files, listing directories, checking system/environment info) is allowed when needed to inform the discussion, provided nothing is modified.
- **Explicit Override**: Only skip the pre-discussion pause when the user explicitly instructs you to go ahead and execute immediately.
