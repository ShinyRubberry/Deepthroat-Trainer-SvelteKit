#!/usr/bin/env python3
"""Pretend to be a DTT party member, so one trainer can be tested without a second board.

  # beacon as a fake peer, so the trainer's roster shows somebody
  tools/party_peer.py --send --party demo --id dtt-ffee01 --name bench

  # push a reward into the party (goes through the device, then to its peers)
  tools/party_peer.py --host 192.168.2.247 --password *** --inject reward level_up '{"level":7}'

  # just print the envelope that would go out
  tools/party_peer.py --print --kind push --name out_of_range '{"level":6}'

Same envelope as the firmware: {v, ts, from, party, mode, kind, name, payload}.
"""

import argparse
import json
import socket
import sys
import time
import urllib.request

BEACON_PORT = 4210


def envelope(kind, name, payload, party, sender, mode="hold", host=0, ssid=""):
    return {
        "v": 1,
        "ts": 0,
        "from": sender,
        "party": party,
        "mode": mode,
        "kind": kind,
        "name": name,
        "payload": payload,
    }


def beacon(fake_id, party, name, ssid):
    return {
        "v": 1,
        "party": party,
        "id": fake_id,
        "name": name,
        "fw": "fake",
        "host": 0,
        "ssid": ssid,
    }


def broadcast_loop(sock, doc, every):
    data = json.dumps(doc).encode()
    print("udp: sending %s to :%d every %ss" % (json.dumps(doc), BEACON_PORT, every))
    while True:
        sock.sendto(data, ("255.255.255.255", BEACON_PORT))
        time.sleep(every)


def sign_in(host, user, password):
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


def inject(host, token, doc):
    body = json.dumps(doc).encode()
    req = urllib.request.Request(
        "http://%s/rest/party/event" % host, data=body,
        headers={"Content-Type": "application/json",
                 "Authorization": "Bearer " + token}, method="POST")
    with urllib.request.urlopen(req, timeout=8) as resp:
        print("rest: %s %s" % (resp.status, resp.read().decode()))


def main():
    ap = argparse.ArgumentParser(description="Fake a DTT party member")
    ap.add_argument("--send", action="store_true", help="send beacons until stopped")
    ap.add_argument("--print", dest="print_only", action="store_true")
    ap.add_argument("--inject", nargs=2, metavar=("KIND", "NAME"),
                    help="post an event through a device: KIND is push or reward")
    ap.add_argument("--payload", default="{}", help="payload JSON object")
    ap.add_argument("--party", default="demo")
    ap.add_argument("--id", dest="fake_id", default="dtt-ffee01")
    ap.add_argument("--name", default="bench")
    ap.add_argument("--ssid", default="dtt-bench")
    ap.add_argument("--mode", default="hold")
    ap.add_argument("--every", type=float, default=2.0)
    ap.add_argument("--host", default="192.168.2.247")
    ap.add_argument("--user", default="admin")
    ap.add_argument("--password")
    args = ap.parse_args()

    try:
        payload = json.loads(args.payload)
    except json.JSONDecodeError as exc:
        raise SystemExit("payload is not JSON: %s" % exc)

    if args.inject:
        if not args.password:
            import getpass
            args.password = getpass.getpass("password: ")
        token = sign_in(args.host, args.user, args.password)
        doc = envelope(args.inject[0], args.inject[1], payload, args.party, "laptop",
                       mode=args.mode)
        inject(args.host, token, doc)
        return

    if args.print_only:
        print(json.dumps(envelope("push", "example", payload, args.party, args.fake_id,
                                  mode=args.mode), indent=2))
        return

    if args.send:
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
        try:
            broadcast_loop(sock, beacon(args.fake_id, args.party, args.name, args.ssid),
                           args.every)
        except KeyboardInterrupt:
            return
    ap.print_help()
    sys.exit(2)


if __name__ == "__main__":
    main()
