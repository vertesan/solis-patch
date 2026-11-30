"""Check numeric option IDs shared by the Android companion, JNI, and saved profiles."""
import re
from pathlib import Path

main = Path(__file__).resolve().parents[1] / "app/src/main"
native = (main / "cpp/runtime/options.hpp").read_text(encoding="utf-8")
companion = (main / "kotlin/com/github/vertesan/solis_patch/config/Options.kt").read_text(encoding="utf-8")


# Position is the ID shipped before enums were introduced. Append new choices;
# changing both implementations together must still preserve existing profiles and APKs.
shipped = {
    "CameraMode": "Free Follow FirstPerson",
    "CameraAction": ("Reset CycleMode NextPerformer PreviousPerformer NextBone PreviousBone ToggleSubmode "
                     "IncreaseFov DecreaseFov ToggleCamera IncreaseMoveSpeed DecreaseMoveSpeed "
                     "IncreaseLookSpeed DecreaseLookSpeed ResetSensitivity ToggleFeedback"),
    "Orientation": "Original Portrait Landscape",
    "ReflectionQuality": "Quarter Third Half Full",
    "LodQuality": "QuarterBias HalfBias NormalBias OneAndHalfBias DoubleBias TripleBias",
    "FollowBone": "Hips LeftUpperLeg RightUpperLeg LeftLowerLeg RightLowerLeg LeftFoot RightFoot Spine Chest Neck Head",
}


def entries(source, enum, pattern):
    body = re.search(rf"enum class {enum}\b[^{{]*\{{([^}}]*)", source, re.S)[1]
    return {name.replace("_", "").lower(): int(value) for name, value in re.findall(pattern, body)}


for native_name, kotlin_name in [
    ("CameraMode", "CameraMode"), ("CameraAction", "CameraAction"),
    ("Orientation", "Orientation"), ("ReflectionQuality", "ReflectionQuality"),
    ("LodQuality", "LodQuality"), ("HumanBone", "FollowBone"),
]:
    cpp = entries(native, native_name, r"(\w+)\s*=\s*(\d+)")
    kt = entries(companion, kotlin_name, r"\b([A-Z_]+)\s*\(\s*(\d+)")
    assert kt and len(kt) == len(set(kt.values())), kotlin_name
    if kotlin_name == "FollowBone":  # The native camera can also select shoulder and arm bones.
        cpp = {name: cpp[name] for name in kt}
    assert cpp == kt, (native_name, cpp, kt)
    assert sorted(kt.values()) == list(range(len(kt))), kotlin_name
    for old_id, name in enumerate(shipped[kotlin_name].split()):
        assert kt[name.lower()] == old_id, (kotlin_name, name, old_id)

print("PASS: companion and native option IDs agree")
