#!/usr/bin/env python3
"""Check the panel menu over REST, on the device, without a finger.

The menu is driven from the glass, and the glass is on Basti's desk, so the menu's own
commands are reachable over HTTP: `menu_open` is published and may be set, `menu_page` is
published, and `menu_press` takes a named action id. They go through the same open, page and
action handlers a tap goes through, which is what makes this a test of the feature rather than
of a parallel one.

    python3 scripts/menu-check.py                      # 192.168.2.248, admin/admin
    python3 scripts/menu-check.py --device http://x --user u --password p

It leaves the device as it found it: the play mode and the goal level are read first and put
back at the end, and any session it starts is stopped.
"""

import argparse
import json
import sys
import time
import urllib.error
import urllib.request

RESULTS = []


def check(label, ok, detail=""):
    RESULTS.append((label, bool(ok), detail))
    print(f"  {'PASS' if ok else 'FAIL'}  {label}{('  -> ' + detail) if detail else ''}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--device", default="http://192.168.2.248")
    parser.add_argument("--user", default="admin")
    parser.add_argument("--password", default="admin")
    parser.add_argument("--settle", type=float, default=2.0, help="seconds to let the device apply a command")
    args = parser.parse_args()
    base = args.device.rstrip("/")
    token = None

    def call(path, data=None, timeout=25):
        request = urllib.request.Request(
            base + path, data=json.dumps(data).encode() if data is not None else None,
            method="POST" if data is not None else "GET")
        request.add_header("Content-Type", "application/json")
        if token:
            request.add_header("Authorization", "Bearer " + token)
        try:
            with urllib.request.urlopen(request, timeout=timeout) as response:
                return json.loads(response.read().decode())
        except urllib.error.HTTPError as error:
            sys.exit(f"{path}: http {error.code}")

    features = call("/rest/features")
    if features.get("security") is not False:
        token = call("/rest/signIn", {"username": args.user, "password": args.password})["access_token"]
    print(f"{base}, firmware {features['firmware_version']}\n")

    def state():
        return call("/rest/trainerState")

    def settings():
        return call("/rest/trainerSettings")

    def post(body):
        return call("/rest/trainerState", body)

    # Named actions, as TrainerMenu.h defines them.
    HOME_PLAY, HOME_SETTINGS, HOME_CLOSE = 0, 1, 2
    PLAY_MODE, PLAY_LEVEL, PLAY_START = 3, 4, 5
    BACK, LEVEL_MINUS, LEVEL_PLUS = 6, 7, 8
    CAL_CAPTURE, MENU_BUTTON = 9, 10
    SETTINGS_WIFI, SETTINGS_CALIBRATION = 11, 12
    CAL_SET_ZERO, CAL_FULL = 13, 14

    def press(action, settle=True):
        post({"menu_press": action})
        if settle:
            time.sleep(args.settle)
        return state()

    st = state()
    check("the menu fields are in the state",
          all(k in st for k in ("menu_open", "menu_press", "menu_page")),
          f"open={st.get('menu_open')} page={st.get('menu_page')} press={st.get('menu_press')}")
    check("the menu starts closed", st.get("menu_open") is False)
    check("the gauge is page 0", st.get("menu_page") == 0)

    mode0, level0 = settings()["play_mode"], st["goal_level"]
    print(f"\nbefore: play_mode={mode0}, goal_level={level0}")
    try:
        frames = state()["display_frames"]
        post({"menu_open": True})
        time.sleep(args.settle)
        st = state()
        check("the menu opens on the home page", st.get("menu_open") is True and st.get("menu_page") == 1,
              f"page={st.get('menu_page')}")
        check("the panel keeps drawing while it is up", st["display_frames"] > frames,
              f"{frames} -> {st['display_frames']}")

        st = press(HOME_PLAY)
        check("PLAY opens the play page", st.get("menu_open") is True and st.get("menu_page") == 2,
              f"page={st.get('menu_page')}")
        check("the press was consumed", st.get("menu_press") == -1)

        mode1 = settings()["play_mode"]
        st = press(PLAY_MODE)
        check("MODE switched the play mode", settings()["play_mode"] != mode0, f"{mode0} -> {settings()['play_mode']}")
        check("the play page stays up after MODE", st.get("menu_page") == 2, f"page={st.get('menu_page')}")

        st = press(PLAY_LEVEL)
        check("LEVEL opens the level page", st.get("menu_page") == 3, f"page={st.get('menu_page')}")
        level1 = st["goal_level"]
        st = press(LEVEL_PLUS)
        check("the level stepped up", st["goal_level"] != level1, f"{level1} -> {st['goal_level']}")
        level2 = st["goal_level"]
        st = press(LEVEL_MINUS)
        check("the level stepped back", st["goal_level"] != level2, f"{level2} -> {st['goal_level']}")

        st = press(BACK)
        check("BACK returns to the play page", st.get("menu_page") == 2, f"page={st.get('menu_page')}")
        st = press(BACK)
        check("BACK returns to the home page", st.get("menu_page") == 1, f"page={st.get('menu_page')}")

        st = press(HOME_SETTINGS)
        check("SETTINGS opens the settings page", st.get("menu_page") == 4, f"page={st.get('menu_page')}")
        st = press(SETTINGS_WIFI)
        check("WI-FI opens the wifi page", st.get("menu_page") == 5, f"page={st.get('menu_page')}")
        st = press(BACK)
        check("wifi BACK returns to settings", st.get("menu_page") == 4, f"page={st.get('menu_page')}")
        st = press(SETTINGS_CALIBRATION)
        check("CALIBRATE opens the choice page", st.get("menu_page") == 6, f"page={st.get('menu_page')}")
        st = press(CAL_FULL)
        check("the calibration guide opens", st.get("menu_page") == 7 and st.get("cal_step", 0) != 0,
              f"page={st.get('menu_page')} cal_step={st.get('cal_step')}")
        st = press(BACK)
        check("guide BACK cancels to the choice page",
              st.get("menu_page") == 6 and st.get("cal_step") == 0,
              f"page={st.get('menu_page')} cal_step={st.get('cal_step')}")
        st = press(BACK)
        check("choice BACK returns to settings", st.get("menu_page") == 4, f"page={st.get('menu_page')}")
        st = press(BACK)
        check("settings BACK returns home", st.get("menu_page") == 1, f"page={st.get('menu_page')}")
        st = press(HOME_CLOSE)
        check("CLOSE leaves the menu", st.get("menu_open") is False and st.get("menu_page") == 0,
              f"page={st.get('menu_page')}")

        mode2 = settings()["play_mode"]
        post({"menu_press": HOME_PLAY})
        time.sleep(args.settle)
        st = state()
        check("a press with no menu open does nothing",
              settings()["play_mode"] == mode2 and st.get("menu_page") == 0,
              f"play_mode still {mode2}")

        post({"menu_press": MENU_BUTTON})
        time.sleep(args.settle)
        check("the menu button opens the menu from the gauge",
              state().get("menu_open") is True and state().get("menu_page") == 1)

        post({"menu_press": CAL_CAPTURE})
        time.sleep(args.settle)
        check("capture on home is ignored", state().get("menu_page") == 1 and state().get("cal_step") == 0)

        post({"menu_open": False})
        time.sleep(args.settle)
        check("menu_open false closes it", state().get("menu_open") is False)

        print("\n--- starting externally switches to the game screen ---")
        post({"menu_open": True})
        time.sleep(args.settle)
        press(HOME_PLAY)
        post({"session_start": True})
        time.sleep(args.settle + 1)
        st = state()
        check("the session started", st.get("session_active") is True)
        check("a started game closes the menu to the gauge",
              st.get("menu_open") is False and st.get("menu_page") == 0,
              f"open={st.get('menu_open')} page={st.get('menu_page')}")

        print("\n--- during a play: the menu opens and offers CANCEL ---")

        post({"menu_open": True})
        time.sleep(args.settle)
        st = state()
        check("the menu opens during a play", st.get("menu_open") is True and st.get("menu_page") == 1,
              f"page={st.get('menu_page')}")

        st = press(HOME_SETTINGS)
        check("SETTINGS opens during a play", st.get("menu_page") == 4, f"page={st.get('menu_page')}")
        st = press(SETTINGS_WIFI)
        check("WI-FI opens during a play", st.get("menu_page") == 5, f"page={st.get('menu_page')}")
        press(BACK)
        st = press(SETTINGS_CALIBRATION)
        check("CALIBRATE is refused during a play",
              st.get("menu_page") == 4 and st.get("cal_step") == 0,
              f"page={st.get('menu_page')} cal_step={st.get('cal_step')}")
        st = press(BACK)
        check("BACK returns to home during a play", st.get("menu_page") == 1, f"page={st.get('menu_page')}")

        mode3, level3 = settings()["play_mode"], state()["goal_level"]
        st = press(HOME_PLAY)
        check("the middle row cancels the game",
              state().get("session_active") is False and st.get("menu_open") is False and st.get("menu_page") == 0,
              f"session={state().get('session_active')} page={st.get('menu_page')}")
        check("cancelling leaves play mode and level alone",
              settings()["play_mode"] == mode3 and state()["goal_level"] == level3)
    finally:
        if state().get("session_active"):
            post({"session_stop": True})
            time.sleep(args.settle)
        call("/rest/trainerSettings", {"play_mode": mode0, "goal_level": level0})
        post({"goal_level": level0})
        time.sleep(args.settle)

    st = state()
    check("the session was stopped again", st.get("session_active") is False)
    post({"menu_open": True})
    time.sleep(args.settle)
    check("and it opens again", state().get("menu_open") is True)
    post({"menu_press": HOME_CLOSE})
    time.sleep(args.settle)

    check("the device is left as it was found",
          settings()["play_mode"] == mode0 and state()["goal_level"] == level0,
          f"play_mode={settings()['play_mode']}, goal_level={state()['goal_level']}")

    failed = [r for r in RESULTS if not r[1]]
    print(f"\n==== {len(RESULTS) - len(failed)}/{len(RESULTS)} checks passed ====")
    for label, _, detail in failed:
        print("  FAILED:", label, detail)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
