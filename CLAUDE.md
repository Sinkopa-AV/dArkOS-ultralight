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
name ANYWHERE in this repo — not in docs, MOTD, comments, filenames,
service names, partition labels, USB gadget strings, boot logos, or any
other public-facing text. The image is application-agnostic.

The app slot is the whole contract:

- `/usr/local/bin/app` — the binary the image boots into. The repo ships
  a placeholder (`app/app`); deploying an application replaces that one
  file. Nothing else in the image knows what it is.
- `app.service` — starts it as `ark`, with `video`/`input`/`audio`.
- `bootsplash.service` — an UNBRANDED grey loading bar, no wordmark and
  no product name; it hands the framebuffer to the application. Any boot
  branding belongs to the application, not to this image.
- `APPDATA` (partition 3, exfat, mounted at `/data`) — shipped empty;
  the application lays out its own directories there.

If a new feature needs an application-specific name to work, the design
is wrong — make it generic or put it in the application.
