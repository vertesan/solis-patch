"""Verify UI text coverage and Android Formatter arguments in supported locales."""
from pathlib import Path
import re
import sys
import xml.etree.ElementTree as ET

RES = Path(__file__).resolve().parents[1] / "app/src/main/res"
LOCALES = {"en": "values", "zh-Hans": "values-b+zh+Hans", "ja": "values-ja", "ko-KR": "values-ko-rKR"}
# The English values for these two names come from Gradle module identity properties.
GENERATED = {"app_name", "configured_module_description"}
TOKEN = re.compile(r"%(?:(\d+)\$)?([-#+ 0,(<]*)(?:\d+)?(?:\.\d+)?([tT])?([a-zA-Z%])")


def arguments(element):
    """Track argument slots; translators may reorder or repeat numbered arguments."""
    slots = set()
    implicit = 1
    last = None
    if element.get("formatted") != "false":
        for index, flags, date, conversion in TOKEN.findall("".join(element.itertext())):
            if conversion in {"%", "n"}:
                continue
            if index:
                last = int(index)
            elif "<" not in flags:
                last = implicit
                implicit += 1
            if last is None or last < 1:
                raise ValueError("Invalid formatter argument in " + ET.tostring(element, encoding="unicode"))
            slots.add((last, date.lower() + conversion.lower()))
    return slots


def read_values(directory, ignored):
    result = {}
    for path in sorted(directory.glob("*.xml")):
        for entry in ET.parse(path).getroot():
            kind = entry.get("type") if entry.tag == "item" else entry.tag
            name = entry.get("name")
            if kind not in {"string", "plurals", "string-array"} or name in GENERATED:
                continue
            key = f"{kind}/{name}"
            if key in ignored:
                continue
            if key in result:
                raise ValueError(f"{path}: duplicate {key}")
            if kind == "string":
                result[key] = {"": arguments(entry)}
            elif kind == "plurals":
                result[key] = {item.attrib["quantity"]: arguments(item) for item in entry.findall("item")}
                if "other" not in result[key]:
                    raise ValueError(f"{path}: {key} needs an 'other' quantity")
            else:
                result[key] = {str(i): arguments(item) for i, item in enumerate(entry.findall("item"))}
    return result


def main():
    declared = {entry.attrib["{http://schemas.android.com/apk/res/android}name"]
                for entry in ET.parse(RES / "xml/locales_config.xml").getroot()}
    if declared != LOCALES.keys():
        raise ValueError(f"Supported locales differ from locales_config.xml: {sorted(declared)}")
    ignored = {f"{entry.get('type', entry.tag)}/{entry.get('name')}"
               for path in (RES / "values").glob("*.xml")
               for entry in ET.parse(path).getroot() if entry.get("translatable") == "false"}
    english = read_values(RES / "values", ignored)
    errors = []
    for locale, directory in LOCALES.items():
        if locale == "en":
            continue
        translated = read_values(RES / directory, ignored)
        for key in sorted(english.keys() ^ translated.keys()):
            errors.append(f"{locale}: {'missing' if key in english else 'unexpected'} {key}")
        for key in sorted(english.keys() & translated.keys()):
            original, local = english[key], translated[key]
            # Each language supplies its own plural categories.
            if not key.startswith("plurals/") and original.keys() != local.keys():
                errors.append(f"{locale}: mismatched items in {key}")
            for item, slots in local.items():
                expected = original.get(item, original.get("other"))
                if slots != expected:
                    errors.append(f"{locale}: {key}[{item}] expects {expected}, found {slots}")
    if errors:
        sys.exit("\n".join(errors))
    print(f"PASS: {len(english)} translatable resources and their format arguments across {', '.join(LOCALES)}")


if __name__ == "__main__":
    main()
