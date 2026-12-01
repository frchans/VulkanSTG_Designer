#!/usr/bin/env python3
"""Extract every localizable English string from the Designer sources.

The Designer supports two translation call styles:

    i18n->tr("module.stage.title", "Stage Editor")   # stable key + English text
    tr("Save failed")                                # plain English source text

Both are keyed by the **English source text** in the JSON catalogs. This script
collects all English strings, writes `resources/i18n/en.json` as the identity
catalog, and reports how many strings each other locale is missing.

Usage:
    python3 scripts/extract_i18n.py            # write en.json + report
    python3 scripts/extract_i18n.py --check    # verify coverage, non-zero exit on gaps
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DESIGNER = ROOT / "designer"
I18N = DESIGNER / "resources" / "i18n"
LOCALES = ["en", "zh-CN", "zh-TW", "ja", "ko"]
NON_EN = [locale for locale in LOCALES if locale != "en"]

STRING = r'"((?:[^"\\]|\\.)*)"'
TR_TWO = re.compile(r"\b(?:tr|translate)\(\s*" + STRING + r"\s*,\s*" + STRING + r"\s*\)", re.S)
TR_ONE = re.compile(r"\b(?:tr|translate)\(\s*" + STRING + r"\s*[,)]", re.S)
# Skip calls where the first argument is obviously a key and there is no fallback.
KEY_LIKE = re.compile(r"^[a-zA-Z0-9_]+(\.[a-zA-Z0-9_]+)+$")

# Dotted i18n keys used by dialog translation binders and shortcut actions, e.g.
#   binder_.bindLabel(label, "dialog.about.title", "About VulkanSTG Designer")
#   context.shortcuts->defineAction("action.stage.insertWave", ...)
DOTTED_KEY = re.compile(r'"((?:action|dialog|module|dock|panel|workspace|stage|danmaku|'
                        r'screens|story|character|audio|fonts|config|bullet)'
                        r'(?:\.[a-zA-Z0-9_]+)+)"')
# dotted key immediately followed by a human readable English fallback
KEY_FALLBACK_PAIR = re.compile(
    r'"(([a-z][a-zA-Z0-9_]*(?:\.[a-zA-Z0-9_]+)+))"\s*,\s*"((?:[^"\\]|\\.)*)"')

SHORTCUT_WORDS = {"edit", "file", "view", "playback", "project", "tools", "help", "tools"}
SHORTCUT_LIKE = re.compile(r"^(Ctrl|Alt|Shift|Cmd|Meta|Fn)[+-]")

ASSET_TYPE_NAMES = [
    "Stages", "Danmaku Patterns", "Screens", "Stories & Endings", "Characters",
    "Dialogues", "Backgrounds", "Audio Library", "Fonts", "Bullet Shapes",
    "Bullet Motions", "Lasers", "Advanced Bullets", "Spell Cards",
    "Game Configs", "Game", "Project", "Assets",
]

MODULE_TITLES = {
    "module.stage.title": "Stage Editor",
    "module.danmaku.title": "Danmaku Editor",
    "module.screens.title": "Screens & Splash",
    "module.story.title": "Story & Endings",
    "module.character.title": "Characters & Portraits",
    "module.background.title": "Backgrounds",
    "module.audio.title": "Audio Library",
    "module.fonts.title": "Game Fonts",
    "module.config.title": "Game Config",
    "module.bullet.title": "Bullet Designer",
}

# Catalog-only keys: short glyph labels for the editor rail. They are looked up
# dynamically ("module.short." + module id) and intentionally differ from their
# key in en.json, so they cannot be collected from the sources. Keep them in the
# generated catalogs (the i18n tests allow dotted catalog-only keys).
MODULE_SHORT = {
    "module.short.stage": "STG",
    "module.short.danmaku": "DAN",
    "module.short.screens": "UI",
    "module.short.story": "TXT",
    "module.short.character": "CHR",
    "module.short.background": "BG",
    "module.short.audio": "AUD",
    "module.short.fonts": "FNT",
    "module.short.config": "CFG",
    "module.short.bullet": "BUL",
}

CATALOG_ONLY = {**MODULE_SHORT}

_CAMEL = re.compile(r"(?<=[a-z0-9])([A-Z])")


def humanize(key: str) -> str:
    """action.saveAll -> 'Save All'; dialog.about.canvasNotCreated -> 'Canvas Not Created'."""
    tail = key.rsplit(".", 1)[-1]
    words = _CAMEL.sub(r" \1", tail).replace("_", " ").split()
    return " ".join(word[:1].upper() + word[1:] for word in words) if words else tail


def unescape(text: str) -> str:
    def replace_unicode(match: "re.Match[str]") -> str:
        try:
            return chr(int(match.group(1), 16))
        except ValueError:
            return match.group(0)

    text = re.sub(r"\\u([0-9a-fA-F]{4})", replace_unicode, text)
    return (
        text.replace("\\n", "\n")
        .replace("\\t", "\t")
        .replace('\\"', '"')
        .replace("\\\\", "\\")
    )


LITERAL = re.compile(r'"((?:[^"\\]|\\.)*)"')


def join_adjacent_literals(source: str) -> str:
    """C++ concatenates adjacent string literals; the catalog key must be the
    concatenated runtime string, not the first fragment."""

    def replace(match: "re.Match[str]") -> str:
        parts = LITERAL.findall(match.group(0))
        if len(parts) < 2:
            return match.group(0)
        return '"' + "".join(parts) + '"'

    previous = None
    while previous != source:
        previous = source
        source = re.sub(
            r'"((?:[^"\\]|\\.)*)"(?:\s*|\s*\n\s*)"((?:[^"\\]|\\.)*)"',
            lambda m: '"' + m.group(1) + m.group(2) + '"',
            source,
        )
    return source


def collect() -> set[str]:
    """English source strings that must exist in every catalog."""
    strings: set[str] = set(MODULE_TITLES.values())
    strings.update(ASSET_TYPE_NAMES)
    for path in sorted(DESIGNER.rglob("*")):
        if path.suffix not in {".cpp", ".hpp"}:
            continue
        if "resources" in path.parts:
            continue
        source = path.read_text(encoding="utf-8", errors="replace")
        # C++ concatenates adjacent string literals at compile time, so
        # tr("first fragment " "second fragment") has one runtime string. Merge
        # such literals before scanning so the catalog key matches what tr() sees.
        source = join_adjacent_literals(source)
        # Two-argument tr(key, fallback): the fallback is the English text.
        for match in TR_TWO.finditer(source):
            fallback = unescape(match.group(2))
            if fallback and not KEY_LIKE.match(fallback):
                strings.add(fallback)
        # One-argument tr("text"): keep only human readable English text; a
        # dotted key without fallback is looked up elsewhere.
        for match in TR_ONE.finditer(source):
            text = unescape(match.group(1))
            if not text or KEY_LIKE.match(text):
                continue
            strings.add(text)
        # Dialog binders: binder.bindLabel(label, "dialog.x.y", "English text").
        for match in KEY_FALLBACK_PAIR.finditer(source):
            fallback = unescape(match.group(3))
            if not fallback or KEY_LIKE.match(fallback):
                continue
            if fallback in SHORTCUT_WORDS or SHORTCUT_LIKE.match(fallback):
                continue
            strings.add(fallback)
        # Shortcut action titles: the ShortcutManager derives an English label
        # from the action id, so those derived labels are catalog keys too.
        for match in DOTTED_KEY.finditer(source):
            key = match.group(1)
            if key.startswith("action.") and not key.endswith(".desc"):
                strings.add(humanize(key))
    return strings


def load(path: Path) -> dict[str, str]:
    if not path.exists():
        return {}
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as error:
        print(f"error: {path} is not valid JSON: {error}", file=sys.stderr)
        return {}
    return {str(k): str(v) for k, v in data.items()}


def write(path: Path, mapping: dict[str, str]) -> None:
    ordered = {key: mapping[key] for key in sorted(mapping)}
    path.write_text(
        json.dumps(ordered, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true", help="fail on missing translations")
    args = parser.parse_args()

    I18N.mkdir(parents=True, exist_ok=True)
    strings = collect()
    english = {text: text for text in strings}
    english.update(CATALOG_ONLY)
    write(I18N / "en.json", english)
    print(f"en: {len(english)} strings -> {I18N / 'en.json'}")

    failed = False
    for locale in NON_EN:
        path = I18N / f"{locale}.json"
        catalog = load(path)
        expected = dict(english)
        missing = sorted(key for key in expected if key not in catalog)
        extra = sorted(key for key in catalog if key not in expected)
        # Keep existing translations, add English placeholders for new strings so
        # the file stays complete and diffable during development.
        merged = {key: catalog.get(key, expected[key]) for key in expected}
        write(path, merged)
        untranslated = sum(1 for text in strings if merged.get(text, text) == text)
        print(
            f"{locale}: {len(merged)} entries, {len(missing)} missing, "
            f"{len(extra)} stale, {untranslated} untranslated"
        )
        if missing and args.check:
            failed = True
    if args.check:
        print("i18n check:", "FAILED" if failed else "OK")
        return 1 if failed else 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
