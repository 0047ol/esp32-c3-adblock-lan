# Contributing

[简体中文](CONTRIBUTING_CN.md)

Choose the edition you are changing. These are independent projects; features are not automatically synchronized. Describe the concrete behavior, validation and limitations in your pull request.

1. Generate an ignored `src/secrets.h`. Never commit device/server credentials.
2. Edit UI files in `demo/`, generate `demo.html`, and review it before generating production headers. Preserve automatic themes, responsive layout and feedback. UI translations belong in `translations.json`; explicit `tr()` calls translate static messages. Never translate user names, notes, domains, keys or JSON bodies. Language preference is separate from authentication.
3. Keep compact FNV40 blocklists, Flash lookup and bounded caches. Keep JSON streaming, ETags, failure preservation and cooperative scheduling.
4. Add meaningful host regression for behavior changes and compile the target edition. Hardware writes require owner authorization, a backup, and verification of board/partition/OTA slot.
5. Review staged files. Do not upload caches, BIN/ELF, user data or raw field logs.

## Local validation

Install Python 3.10+, Node.js 18+ and host `g++` (MinGW or Linux GCC). From the edition directory:

```console
python tools/build_demo.py
python tools/build_dashboard.py
python -m unittest discover -s tools -p "test_*.py"
node --test tools/test_dashboard.mjs
pio run -e c3
```

Some native tests skip or fail explicitly if g++ is missing; skipped does not mean passed. The HTTP header adapter test needs the pinned PlatformIO SDK; build once first. Browser checks should cover Chinese/English, phone/desktop, themes, draft preservation and literal user content. Host tests do not contact boards or real endpoints.

At the repository root:

```console
python -m unittest discover -s tools -p "test_*.py"
python tools/check_public_tree.py .
```

The publication scan must run before generating private configuration/build outputs. It intentionally rejects a workspace containing those files. Screenshot PNGs are allowed only in `docs/images/`; use reviewed synthetic demo data.
