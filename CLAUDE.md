# dArkOS Ultralight

A stripped-down Debian image builder for RK3326 handhelds — a minimal,
application-agnostic base OS. Fork of christianhaitian's dArkOS.

## CRITICAL: git push targets (owner's standing rule, 2026-07-12)

Push ONLY to remotes under `Sinkopa-AV/`. This repo is a FORK — NEVER
commit, push, or open a pull request against its upstream
(`christianhaitian/dArkOS`) or any other repo outside `Sinkopa-AV/`.
Check `git remote -v` before any push. When creating a PR, the base
repository MUST be `Sinkopa-AV/dArkOS-ultralight`, never the upstream
(GitHub defaults fork PRs to the upstream — override it).

## Independence rule

This base OS and the applications deployed onto it are INDEPENDENT
projects. Do not reference the owner's private application projects by
name in this repo's docs, MOTD, or public-facing text — keep the image
application-agnostic (the launcher service and placeholder binary are
just an app slot).
