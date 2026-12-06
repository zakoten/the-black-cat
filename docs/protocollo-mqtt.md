# The Black Cat MQTT protocol

Contract between the web page and the devices. If something changes here, it must change in both.

## Basic idea

There is no server of our own: the MQTT broker (EMQX Serverless) works as a bulletin board.
Every piece of information is a **retained** message: the broker keeps the last message of each
topic and delivers it right away to whoever connects later. So:

- a device that turns on immediately finds the tasks, the configuration and the gestures that arrived while it was offline (FR-14, FR-24);
- the web page, as soon as it opens, sees the last state of each device;
- nobody has to be online at the same time as the other.

Example: at 9 someone adds "Drink water" from their phone. The device is in a pocket with no network.
At 13 it connects to the hotspot, subscribes to its task topic and receives the updated list right away.

All payloads are JSON, ASCII text only (the device font has no accented letters yet),
times in Unix seconds UTC (`at`), dates `YYYY-MM-DD`. Every message has `"v": 1`, the format version.

## Devices

Three fixed ids: `d1`, `d2`, `d3`. The id is written into the firmware at first boot; the configuration says
who owns it and who is paired with whom. No real names in the code: names live only on the broker.

## Topics

Root: `gad/v1`

| Topic | Written by | Read by | Content |
|---|---|---|---|
| `gad/v1/config` | admin (web) | everyone | devices, profiles, pairs, dates |
| `gad/v1/dev/<id>/tasks` | owner's profile (web) | device `<id>`, web | task definitions |
| `gad/v1/dev/<id>/progress` | device `<id>` | web, the device itself (restore) | progress backup |
| `gad/v1/dev/<id>/gestures` | device `<id>` | partner | last gestures sent |
| `gad/v1/dev/<id>/anniversary` | partner's profile (web) | device `<id>` | December 17 message |
| `gad/v1/dev/<id>/command` | admin (web) | device `<id>` | reset |
| `gad/v1/dev/<id>/words` | Discord bot | device `<id>` | written words added from Discord |
| `gad/v1/link/<user>` | profile (web) | Discord bot | code to link Discord (10 minutes) |

All retained, QoS 1.

### config

```json
{
  "v": 1,
  "rev": 4,
  "devices": [
    {"id": "d1", "user": "alpha", "name": "Alpha"},
    {"id": "d2", "user": "beta",  "name": "Beta"},
    {"id": "d3", "user": "gamma", "name": "Gamma"}
  ],
  "pairs": [["d1", "d2"]],
  "together_since": "2020-12-17",
  "birthdays": {"d3": "03-14"}
}
```

- `user`: username of the profile on the web page (same as the MQTT credential).
- `pairs`: only devices in a pair send each other gestures and recognize each other when close (FR-28, FR-30).
- `birthdays`: special event for the unpaired device (FR-32), format `MM-DD`.

### tasks

```json
{
  "v": 1,
  "rev": 7,
  "last_id": 9,
  "tasks": [
    {"id": 1, "title": "Drink water", "type": "daily"},
    {"id": 4, "title": "Stretch", "type": "weekdays", "days": [1, 2, 3, 4, 5]},
    {"id": 9, "title": "Dentist", "type": "once", "date": "2026-12-03"},
    {"id": 10, "title": "Piano lesson", "type": "dates", "dates": ["2026-12-05", "2026-12-12"]}
  ]
}
```

- At most 12 tasks defined and at most 5 on a single day (the page checks this).
- `days`: 0 = Sunday ... 6 = Saturday.
- `dates`: 1 to 8 dates `YYYY-MM-DD` (type `dates`, a task that comes back on a few specific dates).
- `title`: at most 31 ASCII characters.
- `id`: number from 1 to 65535, never reused for a different task (the device uses it to remember which ones were checked).
  `last_id` is the highest id ever used: this way a deleted task does not lend its id to a new one.
- `rev`: grows with every change.

### progress

Written by the device at every connection and after every important change (FR-42).

```json
{
  "v": 1,
  "at": 1795018000,
  "day": "2026-11-18",
  "level": 2,
  "exp_x10": 3000,
  "streak": 1,
  "mult_x10": 11,
  "happiness_x10": 500,
  "done": [1, 4],
  "today": [1, 2, 3, 4, 5],
  "fw": 5
}
```

No steps: they stay on the device (FR-31).
`character` is the character chosen on the device (0 Gad, 1 Noah, 2 Violet, 3 Lyre, 4 Sylvia): the page
shows its portrait. `fw` is the firmware version (present since 5). `exp_x10` is the all-time total (as in the save): it is used to restore progress
if the device loses its memory. `done` and `today` are the ids of today's tasks.

Only a new Gad restores (no save at boot, or just reset): a
device that already has its data ignores this topic, so a fake message cannot change its
progress. A new Gad does not publish its progress until it has received the backup (or until
the backup is missing in two long sessions in a row: then it does not exist). Received exp and streak
are capped (`GAD_EXP_CAP_X10`, `GAD_STREAK_CAP` in `app/core/gad_model.h`).

### gestures

The device publishes its **last 10 gestures sent**. The partner remembers the last `seq`
seen and shows only the new ones: this way a gesture sent while the other was offline still arrives.

```json
{"v": 1, "items": [{"seq": 41, "g": 1, "at": 1795018000}, {"seq": 42, "g": 0, "at": 1795018100}]}
```

`g`: 0 Heart, 1 Miss you, 2 Love you, 3 Hug, 4 Good night (same order as the Messages screen).

### anniversary

Written by the partner in their own profile, read by the receiving device on December 17 (FR-15, FR-17, FR-40).

```json
{"v": 1, "year": 2026, "from": "d1", "text": "Happy 11 years!"}
```

At most 280 characters, ASCII and line breaks only (the page fixes curly apostrophes and quotes by itself). The device saves it and shows it from December 17 of `year`, from 00:00, until
it is opened (at most until the 31st). Empty `text` = letter removed: the device deletes its copy
(a message deleted from the broker is not enough, a device that was off would not know).

### command

```json
{"v": 1, "reset": 2}
```

The device remembers the last reset number it ran. If a higher number arrives it asks for
confirmation on screen ("Erase everything" / "Keep my Gad") and only after a yes does it run the factory
reset (FR-45): erasing everything is decided by whoever holds the device, not by the network. Together with the command, the page also deletes the `progress` backup (empty message),
so the device does not restore the old progress.

### words

Written words added with `/words` from the bot. Same as gestures: the last 20 additions, the device
remembers the last `seq` counted and adds only the new ones (1 exp every 2 words, like steps).

```json
{"v": 1, "items": [{"seq": 3, "n": 850, "at": 1795018000}]}
```

`progress` also contains `words_today` and `focus_min_today` (today's focus minutes that gave exp).

### link

Written by the page when "Link Discord" is tapped in your own profile. The bot (folder `bot/`)
reads it when `/link code:<code>` arrives from Discord, remembers "that Discord account = `<user>`"
and deletes the message.

```json
{"v": 1, "code": "482913", "at": 1795018000}
```

## Discord bot

The bot (Cloudflare Worker, `bot/`) uses the same topics with the MQTT user `bot`:
it reads `config`, `tasks`, `progress`, `gestures` of the device of whoever sends the command,
rewrites `tasks` (`/task add`, `/task remove`) and appends a gesture to `gestures` (`/gesture`),
as if the device had sent it.

## Security

- Encrypted connections only (TLS): port 8883 for the ESP32, 8084 (WebSocket) for the page.
- Every profile and every device has a username and password on the broker.
- Every device should have its own random password (`GAD_MQTT_PASS` in `secrets.h`): whoever
  reads the memory of a lost device cannot get the others'.
- Per-topic permissions (ACL) to set on the broker, if the plan allows it. Without ACL anyone with a
  valid password can read and write every topic, and only the page respects the roles.

  | user | can publish | can read |
  |---|---|---|
  | `dN` (device) | `dev/dN/progress`, `dev/dN/gestures` | `config`, `dev/dN/#`, `dev/<partner>/gestures` |
  | web profile | `dev/<own>/tasks`, `dev/<partner>/anniversary`, `link/<self>` | `config`, `dev/<own>/{tasks,progress}`, `dev/<partner>/{tasks,progress,anniversary}` |
  | `admin` | everything | everything |
  | `bot` | `dev/+/{tasks,gestures,words}`, `link/+` | `config`, `dev/+/{tasks,progress,gestures,words,anniversary}`, `link/+` |

- Even without ACL the damage is limited: a reset must be confirmed on the device, the backup is used only
  by a new Gad, received numbers are capped, and the page reads only the topics the profile
  needs (it does not download its own December 17 message).
- The page remembers the password only with "Remember me"; otherwise it keeps it while the tab is open.
- Every device always has a `tasks` document (the admin creates it empty when saving the configuration):
  this way page and bot, if the list does not arrive, know it is a network problem and do not start from an
  empty list (which would erase the real one). If you deliberately delete the `words` or `gestures` list
  of a device, also delete the bot's KV entry `seen:<topic>`.
- Internet time (NTP) that jumps by more than 2 days must be confirmed by a second sync.
- The location (for sunrise, sunset and weather) is rounded to one decimal place (~10 km).
