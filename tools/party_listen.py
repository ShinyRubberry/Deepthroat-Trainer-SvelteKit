#!/usr/bin/env python3
"""Watch a DTT party from a laptop: poll the event history and decode the UDP wire.

Two sources, one envelope:
  REST  GET /rest/party/events?since=<last>   history, needs the admin login
  UDP   port 4210                              live beacons and events, no login

The REST poll is the reliable path (it survives packet loss and WiFi weirdness);
UDP is what peers see, so it is the honest check of what the radio carries.

  tools/party_listen.py --host 192.168.2.247 --user admin --password *** --watch
  tools/party_listen.py --udp-only
"""

import argparse
import json
import socket
import sys
import time
import urllib.request
import base64

BEACON_PORT = 4210


def decode(packet: bytes):
    """Return (kind, doc) where kind is 'beacon', 'event' or None."""
    try:
        doc = json.loads(packet.decode("utf-8", "replace"))
    except json.JSONDecodeError:
        return None, None
    if not isinstance(doc, dict):
        return None, None
    if "kind" in doc:
        return "event", doc
    if "id" in doc:
        return "beacon", doc
    return None, None


def format_event(doc) -> str:
    payload = doc.get("payload")
    if not isinstance(payload, str):
        payload = json.dumps(payload, separators=(",", ":")) if payload is not None else ""
    return "{:>5}  {:<6} {:<7} {:<16} {:<12} {}".format(
        doc.get("ts", 0),
        str(doc.get("kind", ""))[:6],
        str(doc.get("mode", ""))[:7],
        str(doc.get("name", ""))[:16],
        str(doc.get("from", ""))[:12],
        payload,
    )


def login(host, user, password):
    body = json.dumps({"username": user, "password": password}).encode()
    req = urllib.request.Request(
        "http://%s/rest/signIn" % host, data=body,
        headers={"Content-Type": "application/json"}, method="POST")
    with urllib.request.urlopen(req, timeout=8) as resp:
        data = json.loads(resp.read().decode())
    token = data.get("access_token") or data.get("accessToken") or data.get("token")
    if not token:
        raise SystemExit("no token in signIn reply: %s" % list(data))
    return token


def get_json(host, path, token):
    req = urllib.request.Request(
        "http://%s%s" % (host, path),
        headers={"Authorization": "Bearer " + token})
    with urllib.request.urlopen(req, timeout=8) as resp:
        return json.loads(resp.read().decode())


def udp_loop(port=BEACON_PORT):
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.bind(("", port))
    print("udp: listening on :%d (ctrl-c to stop)" % port)
    seen = {}
    while True:
        packet, addr = sock.recvfrom(2048)
        kind, doc = decode(packet)
        if doc is None:
            continue
        if kind == "event":
            print(format_event(doc))
        elif kind == "beacon":
            key = doc.get("id", "?")
            state = (doc.get("host", 0), doc.get("ssid", ""), doc.get("fw", ""))
            if seen.get(key) != state:
                seen[key] = state
                print("beacon: %s name=%s host=%s ssid=%s fw=%s ip=%s" % (
                    key, doc.get("name"), doc.get("host"),
                    doc.get("ssid"), doc.get("fw"), addr[0]))


def rest_loop(host, token):
    seen = 0
    print("rest: polling /rest/party/events?since= on %s" % host)
    while True:
        try:
            data = get_json(host, "/rest/party/events?since=%d" % seen, token)
        except Exception as exc:  # noqa: BLE001 - the poll must survive a reboot
            print("rest: %s (retrying)" % exc)
            time.sleep(2)
            continue
        for event in data.get("events", []):
            print(format_event(event))
        seen = max(seen, int(data.get("last", seen)))
        time.sleep(1)


def status(host, token):
    for path in ("/rest/party", "/rest/party/peers"):
        print(path, json.dumps(get_json(host, path, token), indent=2))


def main():
    ap = argparse.ArgumentParser(description="Watch or drive a DTT party")
    ap.add_argument("--host", default="192.168.2.247", help="device address")
    ap.add_argument("--user", default="admin")
    ap.add_argument("--password", default=None)
    ap.add_argument("--watch", action="store_true", help="poll the event history")
    ap.add_argument("--status", action="store_true", help="print party state and roster")
    ap.add_argument("--udp-only", action="store_true", help="listen on UDP only, no login")
    args = ap.parse_args()

    if args.udp_only:
        udp_loop()
        return
    if not args.password:
        import getpass
        args.password = getpass.getpass("password: ")
    token = login(args.host, args.user, args.password)
    if args.status:
        status(args.host, token)
    if args.watch or not args.status:
        rest_loop(args.host, token)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        sys.exit(0)
