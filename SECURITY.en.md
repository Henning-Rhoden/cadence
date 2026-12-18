# Security Policy

## Supported versions

Security updates are provided for the current major version:

| Version | Supported |
| :--- | :---: |
| 0.9.x | ✅ |
| Older | ❌ |

## Reporting a vulnerability

Please report security issues **confidentially** through GitHub Security Advisories:

https://github.com/Henning-Rhoden/cadence/security/advisories/new

Do **not** open a public issue for security vulnerabilities. If GitHub Security Advisories is not available, contact the developer through the GitHub profile.

Useful information:

- Cadence version and distribution
- Affected feature (e.g. library scan, tag editing, playlist/CUE import, decoder, online metadata, radio, podcasts, MPRIS)
- Steps to reproduce and possible impact
- If applicable, a minimal proof of concept or a pointer to the affected code

Do not include real credentials, private music files, or personal data; synthetic data is enough for examples.

## Scope

These areas are particularly relevant:

- Memory errors, data races or crashes with a security impact in the audio engine, decoder, metadata or file handling
- Injecting arguments or paths in external calls or when writing tags and artwork
- Weaknesses in TLS validation, URL validation or SHA-256 verification of AppImage tools
- Unintended network access, telemetry, or disclosure of local data
- Bypassing path or file checks, for example during import, export or the cover cache
- Execution of content from metadata, lyrics, artwork or QML text

The following are not security issues under this policy:

- Bugs that occur only with manipulated local files and without a security boundary
- Crashes with no security impact (please report these as a normal issue)
- Problems in external libraries or tools such as Qt, FFmpeg, TagLib, SQLite, miniaudio, or linuxdeploy (please report them there)

## Process

We aim to confirm reports within 72 hours and keep you updated during the investigation. After the fix, the vulnerability is mentioned in the changelog — by agreement.
