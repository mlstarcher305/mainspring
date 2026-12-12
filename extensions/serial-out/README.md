# Serial out

Kind: output driver. Sends signal tracks to a serial device as lines of text: an Arduino, a Teensy, an
ESP32, a motor or relay controller, anything that shows up as a USB serial port. It is the third output
driver beside [DMX lights](../dmx/) and [OSC out](../osc-out/), and the smallest to copy for a device of
your own.

## Using it

1. Install it from Settings > Extensions, then press **Show in Finder** and put the device in `config.json`:

   ```json
   { "devices": [{ "path": "/dev/cu.usbmodem1101", "baud": 115200 }] }
   ```

   On a Mac the path is a `/dev/cu.*` name (`ls /dev/cu.*` lists them); on Linux it is usually
   `/dev/ttyACM0` or `/dev/ttyUSB0`. Restart the extension after changing the file.
2. Add a track from the **+** menu: **Serial value** (a curve from 0 to 1), **Serial servo** (an angle from
   0 to 180) or **Serial cues**.
3. Give each lane an address. That is the name its lines start with, one word such as `servo` or `arm/x`.
4. Draw the curve or place cues and press play.

## What the device receives

One line per message, ending in a newline:

| From | Text (the default) | With `"format": "json"` |
| --- | --- | --- |
| a curve lane named `servo` at 90 | `servo 90` | `{"name":"servo","value":90}` |
| a cue `go` with data `{"scene": 3}` on a lane named `scene` | `scene go 3` | `{"name":"scene","cue":"go","data":{"scene":3}}` |

A curve sends a line when its value changes, at most `rateHz` times a second, and again every
`resendSeconds` so a board that was reset catches up. A cue sends once. Numbers have at most `decimals`
places. In text lines, spaces inside a cue's words become `_`, so a sketch can split every line on spaces.

A sketch that moves a servo and switches a relay:

```cpp
#include <Servo.h>
Servo servo;

void setup() {
  Serial.begin(115200);
  servo.attach(9);
  pinMode(7, OUTPUT);
}

void loop() {
  if (!Serial.available()) return;
  String name = Serial.readStringUntil(' ');
  String rest = Serial.readStringUntil('\n');
  if (name == "servo") servo.write(rest.toInt());
  if (name == "relay") digitalWrite(7, rest.startsWith("on") ? HIGH : LOW);
}
```

## Settings

| Setting | Default | What it does |
| --- | --- | --- |
| `devices` | none | A list of `{ "path", "baud" }`. Every device gets every line |
| `format` | `"text"` | `"text"` or `"json"` |
| `decimals` | 3 | Places after the point |
| `rateHz` | 30 | Frames a second (1 to 200). A slow board at 9600 baud wants a low rate |
| `latencyMs` | 0 | How long the device takes to act; lines go out that much earlier |
| `leadMs` | 60 | How far ahead Signalbox prepares frames |
| `resendSeconds` | 2 | How often an unchanged value is sent again |

The settings can also live in `~/.signalbox/serial-out.json`.

## Good to know

- A device that is not plugged in is waited for and picked up when it appears, and so is one that is
  unplugged and put back. Lines sent while it was away are dropped, because a late command to a motor is
  worse than none. When it comes back the current values are sent at once.
- Opening the port resets most Arduino boards, so the first second of lines after connecting can be lost.
  The resend covers that.
- Only one program can hold a serial port. Close the Arduino serial monitor before starting.
- The extension only writes. Reading sensors back into Signalbox is not part of it.
- Put a group around the tracks to get one **Intensity** and mute for all of them, and see
  [docs/MODULATION.md](../../docs/MODULATION.md#lights-that-move-with-the-sound) to make a level follow the
  sound. Intensity scales lanes marked as a level; the track types here do not mark any, so set
  `"level": true` on a lane with `signals.set` if you want that.
- Windows is not supported yet (the port is set up with `stty`).
