"""Verify that native status values published by this build have display resources."""
import re
from pathlib import Path
from xml.etree import ElementTree as ET

main = Path(__file__).resolve().parents[1] / "app/src/main"
base = ET.parse(main / "res/values/runtime.xml").getroot()
texts = {s.attrib["name"]: (s.text or "").replace(r"\'", "'") for s in base.findall("string")}
names = [item.text.split("/")[-1] for item in base.findall("array[@name='rt_static_messages']/item")]
messages = {texts[name] for name in names}
assert len(messages) == len(names), "duplicate native message keys"
for directory in ("values-b+zh+Hans", "values-ja", "values-ko-rKR"):
    root = ET.parse(main / "res" / directory / "runtime.xml").getroot()
    assert {s.attrib["name"] for s in root.findall("string")} == texts.keys(), directory

# These two calls attach technical data. HookMessages formats them separately.
dynamic_prefixes = {"saved ", "unavailable: unexpected SetActors parameter: "}
reported = set()
for source in (main / "cpp/features", main / "cpp/runtime"):
    for path in source.rglob("*"):
        if path.suffix not in {".cpp", ".hpp"}:
            continue
        code = path.read_text(encoding="utf-8")
        for call in re.finditer(r"\b(report|feedback)\((.*?)\);", code, re.S):
            fn, args = call.groups()
            if args.startswith("const char*"):
                continue  # declaration or definition
            if fn == "report":
                args = args.partition(",")[2]
            reported.update(re.findall(r'"([^"]*)"', args))
missing = reported.difference(messages, dynamic_prefixes)
assert not missing, f"Missing localized diagnostic messages: {sorted(missing)}"
print(f"PASS: {len(messages)} native diagnostic messages and {len(texts)} translated runtime resources")
