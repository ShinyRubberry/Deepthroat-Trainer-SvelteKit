#!/usr/bin/env python3
"""Check that schema/trainer.json matches the firmware's JSON maps.

The schema is the shared contract. This reads the `read()` block of
TrainerStateService.h and TrainerSettingsService.h, expands the dynamic level and
preset families, and fails if either side has a key the other does not.

    python3 scripts/check-contract.py
"""

import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def read_keys(path: Path, marker: str) -> set[str]:
    text = path.read_text()
    start = text.index(marker)
    end = text.index("static StateUpdateResult update", start)
    keys = set(re.findall(r'root\["([a-z0-9_]+)"\]', text[start:end]))
    return keys


def dynamic_settings_keys() -> set[str]:
    keys = set()
    for i in range(1, 11):
        keys.add(f"level{i}_mm")
        keys.add(f"level{i}_max_mm")
    for i in range(1, 5):
        keys.add(f"ladder_preset{i}_name")
        keys.add(f"ladder_preset{i}_base")
        keys.add(f"ladder_preset{i}_width")
        keys.add(f"ladder_preset{i}_levels")
    return keys


def main() -> int:
    schema = json.loads((ROOT / "schema/trainer.json").read_text())
    state = set(schema["state"])
    settings = set(schema["settings"])

    firmware_state = read_keys(ROOT / "src/TrainerStateService.h", "static void read(TrainerState")
    firmware_settings = read_keys(
        ROOT / "src/TrainerSettingsService.h", "static void read(TrainerSettings"
    )
    firmware_settings |= dynamic_settings_keys()

    problems = []
    for name, schema_keys, firmware_keys in (
        ("state", state, firmware_state),
        ("settings", settings, firmware_settings),
    ):
        missing_in_schema = sorted(firmware_keys - schema_keys)
        missing_in_firmware = sorted(schema_keys - firmware_keys)
        if missing_in_schema:
            problems.append(f"{name}: firmware has keys the schema lacks: {missing_in_schema}")
        if missing_in_firmware:
            problems.append(f"{name}: schema has keys the firmware lacks: {missing_in_firmware}")

    if problems:
        for problem in problems:
            print("FAIL", problem)
        return 1

    print(f"contract: {len(state)} state keys, {len(settings)} settings keys, both sides agree")
    return 0


if __name__ == "__main__":
    sys.exit(main())
