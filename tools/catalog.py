"""Compile both Win32 translations. Preserve the order and type of every printf argument."""

import json
import re
from pathlib import Path

source = Path("windows")


def unique(pairs):
    if len(dict(pairs)) != len(pairs):
        raise ValueError("Duplicate translation")
    return dict(pairs)


messages = json.loads(
    (source / "strings.json").read_text(encoding="utf8"), object_pairs_hook=unique
)
fmt = re.compile(r"%(?:%|[-0-9.]*?(?:ll|l|h)?[sudiXx])")


def args(value):
    if not value or "%" in fmt.sub("", value) or "\0" in value:
        raise ValueError(value)
    return fmt.findall(value)


rows = []
for key, msg in messages.items():
    if (
        not re.fullmatch("[A-Za-z][A-Za-z0-9]*", key)
        or set(msg) != {"en", "ru"}
        or args(msg["ru"]) != args(msg["en"])
    ):
        raise ValueError(f"Bad translation: {key}: {msg}")
    row = ", ".join(
        "L" + json.dumps(msg[lang], ensure_ascii=False) for lang in ("ru", "en")
    )
    rows.append(f"  [MSG_{key}] = {{{row}}},")
ids = ", ".join("MSG_" + key for key in messages)
out = (
    "#pragma once\nenum Message {"
    + ids
    + ", MSG_COUNT};\nstatic const wchar_t *const catalog[MSG_COUNT][2] = {\n"
    + "\n".join(rows)
    + "\n};\n"
)
Path("build/messages.h").write_text(out, encoding="utf8")
print(f"PASS {len(messages)} RU/EN message pairs and format arguments")
