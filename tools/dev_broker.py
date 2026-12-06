"""Local MQTT broker to test the web page and the fake device on the PC.

No account, no data online: everything stays on this computer.
  MQTT        127.0.0.1:1883   (like the ESP32, but without TLS)
  WebSocket   127.0.0.1:9001   (like the web page)

Start:  tools\\.venv\\Scripts\\python tools\\dev_broker.py
"""
import asyncio
import logging

from amqtt.broker import Broker

CONFIG = {
    "listeners": {
        "default": {"type": "tcp", "bind": "127.0.0.1:1883"},
        "ws": {"type": "ws", "bind": "127.0.0.1:9001"},
    },
    "plugins": {
        # Locally we accept anyone: the real passwords live only on EMQX.
        "amqtt.plugins.authentication.AnonymousAuthPlugin": {"allow_anonymous": True},
    },
}


async def main() -> None:
    broker = Broker(CONFIG)
    await broker.start()
    print("Local broker ready: mqtt://127.0.0.1:1883  ws://127.0.0.1:9001")
    await asyncio.Event().wait()


if __name__ == "__main__":
    logging.basicConfig(level=logging.WARNING)
    asyncio.run(main())
