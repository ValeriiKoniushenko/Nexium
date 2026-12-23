---
name: create-issue
description: Create an issue in YouTrack, project Nexium (NEX). Use when the user asks to create, file, or log a task, issue, bug, feature, or ticket.
---

# Create Issue

Create the issue with the YouTrack MCP (`create_issue`, project `NEX`), not in Gitea. If the
YouTrack MCP isn't available, say so and stop.

## Fields

Use these values unless the user gives others:

| Field       | Value                                                                       |
| ----------- | --------------------------------------------------------------------------- |
| Title       | Brief and strict: what is wrong or what to do                               |
| Type        | `Bug`, `Task`, or `Feature`. Always set it: YouTrack defaults to `Bug`      |
| Priority    | `Normal`                                                                    |
| Stage       | `Backlog`                                                                   |
| Assignee    | Leave out, so the issue stays unassigned                                    |
| Board       | Nexium Kanban Board. NEX issues appear there on their own, nothing to set   |
| Description | Optional, see below                                                         |

## Description

- Add only facts and code snippets you are more than 90% sure of; check them in the code
  first. If nothing passes, leave the description empty.
- Keep only what helps to do the work: the cause, the place (`path/File.cpp`, function), a
  short snippet, how to reproduce.
- Be brief. No filler, no repeating the title, no empty template sections.

Reply with the issue ID and link.
