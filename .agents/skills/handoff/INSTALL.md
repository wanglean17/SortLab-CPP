# Install Matt Pocock Handoff Skill: Pass Context to the Next Agent (Cross-Agent Guide)

Copy the `handoff/` folder into your coding agent's skills directory.

## 1. Google Antigravity

- **Project-scoped (recommended)**: place `handoff/` at `.agents/skills/handoff/` in your repository root (verified against Antigravity CLI 1.5.21 and built-in `agy-customizations/SKILL.md`).
- **Global (machine-wide)**: place `handoff/` at `~/.gemini/config/skills/handoff/` (documented in built-in `agy-customizations/SKILL.md`; machine-global reload not live-tested in this build).

## 2. Claude Code

- **Project-scoped**: place `handoff/` at `.claude/skills/handoff/` (docs: https://code.claude.com/docs/en/skills).
- **Global**: place `handoff/` at `~/.claude/skills/handoff/` (docs: https://code.claude.com/docs/en/skills).

## 3. OpenAI Codex / Cursor (Not Locally Live-Tested)

- **OpenAI Codex**: place `handoff/` at `.agents/skills/handoff/` (docs: https://developers.openai.com/codex/skills; not locally live-tested by this package).
- **Cursor**: reference `handoff/SKILL.md` from `.cursor/rules/` or `AGENTS.md` (not locally live-tested; confirm discovery path in Cursor docs: https://docs.cursor.com/context/rules).

## 4. Verify Installation (Read-Only)

Run `scripts/verify.sh` using the directory where you installed `handoff`:

```bash
# Antigravity / Codex project install:
bash .agents/skills/handoff/scripts/verify.sh

# Antigravity global install:
bash ~/.gemini/config/skills/handoff/scripts/verify.sh

# Claude Code project install:
bash .claude/skills/handoff/scripts/verify.sh

# Claude Code global install:
bash ~/.claude/skills/handoff/scripts/verify.sh
```
