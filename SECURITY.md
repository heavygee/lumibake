# Security

## Scope

lumibake is a local bake CLI. It reads audio paths you pass, loads projectM
presets from disk, and starts ffmpeg with an argument vector to decode and mux.
A crafted path or preset is the main risk.

## Reporting

**Do not open a public GitHub Issue** for credential exposure, path injection,
or other vulnerabilities.

**Primary path:** use GitHub **Private vulnerability reporting**.

1. Open [Report a vulnerability](https://github.com/heavygee/lumibake/security/advisories/new)
   (same URL works once Private vulnerability reporting is enabled in
   Settings → Code security — researchers also see **Report a vulnerability**
   on the Advisories page).
2. Maintainers triage via Security advisories; coordinated disclosure only.

**Fallback:** if you cannot use the form, contact the repository owner through
their GitHub profile and title the note `lumibake security`. This project does
not publish an email address. Do not file a public issue.

Do **not** paste live secrets, session cookies, or recovery codes into the report
body beyond what is needed to prove impact; redact where possible.

## Rules for contributors and agents

- Never log or commit passwords, tokens, or API cookies.
- Treat audio and output paths as untrusted filenames. The baker passes those
  paths to ffmpeg as argv and does not run a shell.
- Keep `.env` files out of git.

## Prod / staging

lumibake has no hosted service. "Production" means a bake you publish, for
example a VRChat video URL. Treat output MP4s as public once you upload them.
