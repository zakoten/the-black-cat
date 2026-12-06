"""Fake device: behaves on the broker like the ESP32 (see docs/protocollo-mqtt.md).

Used to test the web page without hardware.

Examples (with the local broker running):
  tools\\.venv\\Scripts\\python tools\\fake_device.py d1                 listens 20 s, publishes progress
  tools\\.venv\\Scripts\\python tools\\fake_device.py d1 --gesture 1     sends "Miss you" to the partner
  tools\\.venv\\Scripts\\python tools\\fake_device.py d2 --seconds 60    listens longer
"""
import argparse
import datetime as dt
import json
import time

import paho.mqtt.client as mqtt

ROOT = "gad/v1"
GESTURES = ["Heart", "Miss you", "Love you", "Hug", "Good night"]


class FakeDevice:
    def __init__(self, dev_id: str):
        self.id = dev_id
        self.config = None
        self.tasks = None
        self.my_gestures = None          # my gestures topic, to append to
        self.partner = None
        self.last_seen_seq = 0
        self.client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=f"fake-{dev_id}")
        self.client.on_connect = self.on_connect
        self.client.on_message = self.on_message

    def topic(self, dev, name):
        return f"{ROOT}/dev/{dev}/{name}"

    def on_connect(self, client, userdata, flags, reason, props):
        print(f"[{self.id}] collegato")
        for name in ("tasks", "anniversary", "command", "gestures"):
            client.subscribe(self.topic(self.id, name), qos=1)
        client.subscribe(f"{ROOT}/config", qos=1)

    def on_message(self, client, userdata, msg):
        text = msg.payload.decode("utf-8", "replace")
        if not text:
            return
        data = json.loads(text)
        if msg.topic == f"{ROOT}/config":
            self.config = data
            self.partner = self.find_partner()
            print(f"[{self.id}] config rev {data.get('rev')}: partner = {self.partner}")
            if self.partner:
                client.subscribe(self.topic(self.partner, "gestures"), qos=1)
        elif msg.topic == self.topic(self.id, "tasks"):
            self.tasks = data
            print(f"[{self.id}] task rev {data.get('rev')}:")
            for t in self.today_tasks():
                print(f"    - {t['title']}")
            self.publish_progress()
        elif msg.topic == self.topic(self.id, "gestures"):
            self.my_gestures = data
        elif self.partner and msg.topic == self.topic(self.partner, "gestures"):
            for item in data.get("items", []):
                if item["seq"] > self.last_seen_seq:
                    print(f"[{self.id}] gesto ricevuto: {GESTURES[item['g']]}")
                    self.last_seen_seq = item["seq"]
        elif msg.topic == self.topic(self.id, "anniversary"):
            print(f"[{self.id}] messaggio anniversario: {data.get('text')!r}")
        elif msg.topic == self.topic(self.id, "command"):
            print(f"[{self.id}] comando: {data}")

    def find_partner(self):
        for a, b in self.config.get("pairs", []):
            if a == self.id:
                return b
            if b == self.id:
                return a
        return None

    def today_tasks(self):
        today = dt.date.today()
        weekday = (today.weekday() + 1) % 7      # Python: Monday = 0, ours: Sunday = 0
        out = []
        for t in (self.tasks or {}).get("tasks", []):
            if (t["type"] == "daily"
                    or (t["type"] == "weekdays" and weekday in t.get("days", []))
                    or (t["type"] == "once" and t.get("date") == today.isoformat())):
                out.append(t)
        return out[:5]

    def publish_progress(self):
        today = [t["id"] for t in self.today_tasks()]
        done = today[: len(today) // 2]           # pretends to have done half the tasks
        payload = {
            "v": 1, "at": int(time.time()), "day": dt.date.today().isoformat(),
            "level": 3, "exp_x10": 4350, "streak": 2, "mult_x10": 12,
            "happiness_x10": 500 + 100 * len(done), "done": done, "today": today,
        }
        self.client.publish(self.topic(self.id, "progress"), json.dumps(payload), qos=1, retain=True)
        print(f"[{self.id}] progressi pubblicati ({len(done)}/{len(today)} task)")

    def send_gesture(self, g):
        items = list((self.my_gestures or {}).get("items", []))
        seq = (items[-1]["seq"] + 1) if items else 1
        items.append({"seq": seq, "g": g, "at": int(time.time())})
        payload = {"v": 1, "items": items[-10:]}
        self.client.publish(self.topic(self.id, "gestures"), json.dumps(payload), qos=1, retain=True).wait_for_publish()
        print(f"[{self.id}] gesto inviato: {GESTURES[g]} (seq {seq})")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("id", choices=["d1", "d2", "d3"])
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=1883)
    ap.add_argument("--gesture", type=int, choices=range(5))
    ap.add_argument("--seconds", type=float, default=20)
    args = ap.parse_args()

    dev = FakeDevice(args.id)
    dev.client.connect(args.host, args.port)
    dev.client.loop_start()
    time.sleep(1.5)                                # time to receive the retained messages
    if args.gesture is not None:
        dev.send_gesture(args.gesture)
        time.sleep(0.5)
    else:
        if dev.tasks is None:
            dev.publish_progress()
        time.sleep(args.seconds)
    dev.client.loop_stop()
    dev.client.disconnect()


if __name__ == "__main__":
    main()
