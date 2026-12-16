---
name: handoff
description: Use when a user asks for a handoff or session summary for another agent; compact the current conversation into a continuation document with exact artifacts, remaining work, and suggested skills.
argument-hint: "What will the next session be used for?"
disable-model-invocation: true
---

## Overview

This skill helps you pass context to the next agent by creating a structured handoff document. It compacts the current conversation into a continuation document that includes exact artifacts, remaining work, and suggested skills for the next agent to use.

## Workflow Steps

1. **Receive Request**: User asks for a handoff or session summary for another agent
2. **Analyze Conversation**: Review the current conversation to identify key artifacts, work items, and blockers
3. **Create Handoff Document**: Generate a structured document containing:
   - Current state of the work
   - Artifact or path carrying the work
   - Remaining uncertainty or blockers
   - One next action
   - Suggested skills for the next agent
4. **Save Document**: Save to the temporary directory of the user's OS
5. **Verify Content**: Ensure all required elements are present and sensitive information is redacted

## Prerequisites

- The user must have an active conversation with the current agent
- The conversation should contain relevant artifacts, work items, or blockers that need to be communicated to the next agent
- Arguments may be provided to describe the focus of the next session

## Completion Check

Before saving, verify that the handoff:
- Names the current state
- Identifies the artifact or path that carries the work
- Lists remaining uncertainty or blocker
- Specifies one next action
- Includes a suggested skills section

Confirm that sensitive information and content already captured in referenced artifacts are not copied into the handoff.

## Key Instructions

- Write a handoff document summarizing the current conversation so a fresh agent can continue the work
- Save to the temporary directory of the user's OS - not the current workspace
- Include a "suggested skills" section in the document, naming which skills the next agent should call the Skill tool for
- Do not duplicate content already captured in other artifacts (specs, plans, ADRs, issues, commits, diffs). Reference them by path or URL instead
- Redact any sensitive information, such as API keys, passwords, or personally identifiable information
- If the user passed arguments, treat them as a description of what the next session will focus on and tailor the doc accordingly
