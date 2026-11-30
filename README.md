# GreenDrop – Water Level Indicator

An Arduino Nano based alarm for a 1000L water tank. Two float switches detect the
**500L (half)** and **1000L (full)** levels, and a buzzer alerts you:

| Water level | Alert |
|---|---|
| Below 500L | Silent |
| Reaches 500L | 3 short beeps **once** (300 ms on / 200 ms off), then silent |
| Reaches 1000L | Fast pulsing alarm (200 ms on / 200 ms off) until the level drops |

## Features

- Non-blocking firmware (`millis()` timing, no `delay()`), so the alarm never freezes the program
- Software debounce (default 2 s) so ripples and splashes do not cause false alarms
- Full alarm has priority over everything else
- 500L notification fires once per fill and re-arms only when water drops below the 500L switch
- Every timing and the beep count is a single constant at the top of the sketch


## Hardware (bill of materials)

| Qty | Part | Notes |
|---|---|---|
| 1 | Arduino Nano (ATmega328P) | Clone or original |
| 2 | Float switches (normally open) | Must be rated for water and the tank material |
| 1 | 5V **active** piezo buzzer | Active = has its own oscillator, just needs 5V |
| 1 | 5V power supply or USB adapter | 5V 1A is plenty |
| – | Wire, enclosure, waterproof cable glands | Keep the Arduino dry and away from the tank splash zone |
| 1 (optional) | NPN transistor (2N2222) + 1 kΩ resistor | Only if the buzzer draws more than ~20 mA |

## Wiring

| Component | Arduino Nano pin |
|---|---|
| 500L float switch, wire 1 | D2 |
| 500L float switch, wire 2 | GND |
| 1000L float switch, wire 1 | D3 |
| 1000L float switch, wire 2 | GND |
| Buzzer (+) | D8 |
| Buzzer (−) | GND |

```
                 Arduino Nano
              ┌───────────────┐
 500L switch ─┤ D2            │
 1000L switch ┤ D3            │
   Buzzer (+) ┤ D8            │
              │               │
  all returns ┤ GND           │
              └───────────────┘
```

No external resistors are needed for the switches: the sketch enables the internal
pull-up resistors (`INPUT_PULLUP`). A closed switch pulls the pin to GND, so
**LOW means water has reached that switch**.

**Mounting the floats:** place the 500L float at the height where the tank holds 500L,
and the 1000L float at the full mark. Fill with a measured volume once and adjust.
Mount them so the float swings freely and cannot touch the tank wall or pipes.

## Architecture

The firmware is a single `loop()` that runs four steps on every pass, with no blocking
calls:

1. **Read and debounce** both switches
2. **Re-arm** the half notification if the water is below 500L
3. **Full alarm check** (highest priority, returns early)
4. **Half notification check** (runs only if the full alarm is not active)

```mermaid
flowchart TD
    A[loop starts] --> B[Debounce D2 and D3]
    B --> C{Below 500L?}
    C -- yes --> D[Re-arm half notification<br/>cancel running beeps]
    C -- no --> E
    D --> E{1000L switch<br/>stably LOW?}
    E -- yes --> F[Stop half beeps<br/>pulse buzzer 200ms on / 200ms off]
    F --> A
    E -- no --> G[Stop full alarm]
    G --> H{500L reached AND<br/>not yet notified?}
    H -- yes --> I[Start 3-beep sequence<br/>mark as notified]
    H -- no --> J
    I --> J[Advance beep sequence<br/>non-blocking]
    J --> A
```

### Components inside the sketch

| Part | Responsibility |
|---|---|
| `DebouncedInput` struct + `updateDebounce()` | Accepts a switch change only after it stays unchanged for `DEBOUNCE_MS` |
| `runFullAlarm()` / `stopFullAlarm()` | Toggles the buzzer on a timer while the tank is full |
| `startHalfBeeps()` / `runHalfBeeps()` / `stopHalfBeeps()` | Plays the finite beep sequence step by step |
| `halfNotified` flag | Guarantees the 3 beeps play only once per fill |

### Behavior rules

- The full alarm **always wins**: it cancels any half-full beeps in progress.
- After the full alarm ends, the 3 beeps do **not** replay if the water is still above 500L.
- If the water drops below 500L, the notification re-arms for the next fill.
- If the tank is already at a switch level at power-up, it is announced after the debounce time.

## Configuration

Edit the constants in the `SETTINGS (EDIT THESE)` block of `src/main.cpp` (or `water_level_alarm.ino`):

| Constant | Default | Effect |
|---|---|---|
| `HALF_BEEP_COUNT` | 3 | Number of beeps at 500L |
| `HALF_BEEP_ON_MS` | 300 | Length of each half-full beep |
| `HALF_BEEP_OFF_MS` | 200 | Gap between half-full beeps |
| `FULL_ALARM_ON_MS` | 200 | Pulse length of the full alarm |
| `FULL_ALARM_OFF_MS` | 200 | Pause between full alarm pulses |
| `DEBOUNCE_MS` | 2000 | How long a switch must stay stable. Raise it if waves still trigger false alarms |

## Upload instructions

### Option A: PlatformIO (C++ project, `src/main.cpp`)

1. Install [VS Code](https://code.visualstudio.com/) and its **PlatformIO IDE** extension
   (or the PlatformIO Core CLI).
2. Open the `GreenDrop-water-level-indicator` folder.
3. Plug in the Nano and run:
   ```bash
   pio run -t upload
   ```
4. If the upload fails on a clone board, edit `platformio.ini` and change the board to
   `nanoatmega328` (old bootloader).

### Option B: Arduino IDE (`.ino`)

1. Install the [Arduino IDE](https://www.arduino.cc/en/software).
2. Open `water_level_alarm/water_level_alarm.ino`.
3. Select **Tools → Board → Arduino Nano**.
4. Select **Tools → Processor → ATmega328P** (try *ATmega328P (Old Bootloader)* if the upload fails, which is common with clone boards).
5. Select the correct **Tools → Port**, then click **Upload**.

## Testing checklist

Test on the bench before installing in the tank:

- [ ] Short D2 to GND for 3+ seconds → 3 beeps, then silence
- [ ] Keep D2 shorted → no repeat beeps
- [ ] Release D2, then short it again → 3 beeps again
- [ ] Short D3 to GND for 3+ seconds → fast continuous pulsing
- [ ] Short D2 and D3 together → only the fast alarm sounds
- [ ] Tap a switch wire to GND for a fraction of a second → nothing happens (debounce works)
- [ ] Release D3 → alarm stops

## Troubleshooting

| Problem | Likely cause |
|---|---|
| Buzzer is always on or never stops | Switch wiring inverted or a wire is shorted to GND |
| Buzzer makes a weak or constant tone | You have a passive buzzer; use an active one |
| Upload fails | Wrong processor or bootloader option, or a charge-only USB cable |
| False alarms from splashing | Increase `DEBOUNCE_MS` and fit a stilling tube around the float |
| Alarm triggers late | Debounce delay; lower `DEBOUNCE_MS` |

## Safety notes

- Keep the Arduino and all connections outside the tank and protected from moisture.
- Use only low voltage (5V) near the water.
- Float switches can stick over time; test them periodically.

## Possible improvements

- LED indicators for each level
- A mute button for the full alarm
- Pump relay control with a safe cut-off
- Wi-Fi or SMS notifications (ESP8266/ESP32)
