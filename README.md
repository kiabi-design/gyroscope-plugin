# gyro-aim for PS4

gyro-aim is a GoldHEN plugin that adds gyro-assisted camera aiming to PS4 games that do not have native gyro support. It hooks the gamepad input path and translates the DualShock 4 gyroscope into right-stick movement so you can aim by moving the controller.

## What it does

- Gives you gyro aiming in games that only support a normal stick.
- Uses the controller's gyroscope and accelerometer to reduce drift and keep aiming stable.
- Works while L2 is held, and can be disabled temporarily with L3+R3 if needed.
- Supports per-title config overrides so you can tune one game without affecting others.

> This is an experimental plugin. Use it cautiously in online or anti-cheat titles.

## Requirements

- A jailbroken PS4 running GoldHEN
- A DualShock 4 or compatible controller with gyro support
- FTP or another way to copy files to the console

## Installation on a jailbroken PS4

1. Copy the plugin binary to the GoldHEN plugin folder on the console:
   - Source file in this repo: build/prx_final/gyro_aim.prx
   - Destination on the PS4: /data/GoldHEN/plugins/gyro_aim.prx
2. Add the plugin to /data/GoldHEN/plugins.ini:

```ini
[default]
/data/GoldHEN/plugins/gyro_aim.prx
```

3. Copy gyroaim.ini.example to /data/GoldHEN/gyroaim.ini and edit it.
4. Launch a game.

## How to use it

- Hold L2 to activate gyro aim.
- Move the controller to steer the camera.
- Release L2 to stop aiming.
- Press L3+R3 to toggle gyro aiming on or off at runtime.
- Hold the touchpad for about one second to force recalibration if the controller was moved while the plugin loaded.
- Press R1 + D-pad Left to open the in-game settings menu (see below).

## In-game settings menu

Press the menu combo (default **R1 + D-pad Left**, change it with `MenuButtons`) at any time during a game. **The game keeps running while the menu is open**: every button, both sticks and the triggers still reach the game and gyro aiming keeps working, so you can tune values and test them immediately. Only the buttons the menu uses are hidden from the game while it is open:

| Button | Action |
|---|---|
| D-pad Up / Down | select item |
| D-pad Left / Right | change value (hold to repeat; holding longer speeds it up) |
| Touchpad click (`MenuSelectButtons`) | toggle on/off, run an action (Recalibrate / Save / Reload), or reset a number to its default |
| Options (`MenuBackButtons`) | close the menu |

Items: gyro on/off, invert horizontal, invert vertical, speed horizontal, speed vertical, dead zone, dead zone bias, smoothing, damping, saturation, yaw from Z, yaw tilt weight, L2 trigger threshold, gyro drift correction, stick drift correction, recalibrate gyro, save target, save, reload.

Changes take effect immediately but are only written to disk when you pick "Save to gyroaim.ini". "Save target" chooses between the current game only (a `[TITLE_ID]` section) or all games (`[default]`). Saving rewrites gyroaim.ini: comments in the file are not preserved, and the previous version is copied to gyroaim.ini.menu.bak the first time you save in a session.

### On-screen overlay (experimental)

By default the menu is shown with PS4 notifications (`MenuRender = notify`). Set `MenuRender = overlay` to draw a real panel on screen instead. This works by writing the panel into the game's video frame buffer, which only works for games whose frame buffers are **linear 32-bit** (not tiled, not HDR). If the game's buffers are not supported the plugin falls back to notifications automatically, and logs one line per buffer set (`overlay: buffer set ... SUPPORTED / unsupported`) to the GoldHEN log so you can see why. This mode installs an extra hook (`sceVideoOutRegisterBuffers`); if a game crashes at launch with it, switch back to `notify`.

## Configuration

The config file is an INI file. A [default] section applies to all games. A per-title section such as [CUSA00001] overrides the defaults for that specific game.

A good starting point is the bundled example file, gyroaim.ini.example.

```ini
[default]
Enabled = true
DeadZone = 0.02
DeadZoneBias = 20
DeadZoneBiasRampScale = 4.0
TriggerThreshold = 250
GyroToggleButtons = L3 R3
MenuEnabled = true
MenuButtons = R1 LEFT
MenuSelectButtons = TOUCH_PAD
MenuBackButtons = OPTIONS
MenuRender = notify
GainRates_H = 0.02 0.05 0.15 0.40 1.00 100.0
GainValues_H = 140 100 70 50 35 25
LowPassAlpha = 0.5
DampingFactor = 0.12
SaturationStrength = 2.0
InvertX = true
InvertY = true
YawFromZ = true
YawTiltWeight = 0.3
DriftCorrectionEnabled = true
BiasAlpha = 0.01
BiasMaxCorrectionStep = 0.05
BiasStationarySamples = 60
BiasDeltaEmaAlpha = 0.2
BiasStillnessDeltaThreshold = 0.01
BiasStillnessMagnitudeThreshold = 0.20
BiasSettleSamples = 50
BiasDriftAccumThreshold = 0.01
BiasMaxTotalDeviation = 0.10
SensitivityH = 1.0
SensitivityV = 1.0
FlickMagThreshold = 0.40
FlickSuppressionSamples = 30
FlickSuppressionDeadzoneScale = 5.0
FlickSuppressionGainCap = 30.0
StickDriftCorrectionEnabled = true
StickCenterAlpha = 0.01
StickCenterMaxCorrectionStep = 0.5
StickStationarySamples = 60
StickDeltaEmaAlpha = 0.2
StickStillnessDeltaThreshold = 1.0
StickMaxPlausibleDrift = 30.0
StickCenterMaxDeviation = 40.0
```

### Available knobs

- Enabled: Turns the plugin on or off.
- DeadZone: Minimum angular velocity before the gyro output starts to matter. Increase it if the camera feels too twitchy.
- DeadZoneBias: Adds a small floor so very small motions do not disappear entirely. Raise it if the aim feels too weak near neutral.
- TriggerThreshold: How hard L2 must be pressed before gyro aim engages. The value is from 0 to 255.
- GyroToggleButtons: button combination to toggle gyro aim in-game
- MenuEnabled: Turns the in-game settings menu hotkey on or off.
- MenuButtons: Button combination that opens the in-game menu (default R1 LEFT). R1 is never hidden from the game; pick buttons that are harmless in your games.
- MenuSelectButtons / MenuBackButtons: Buttons the menu captures (hides from the game) while open for select/confirm and back/close. Defaults TOUCH_PAD and OPTIONS. You can use CROSS / CIRCLE like GTA mod menus, but then those buttons stop working in the game while the menu is open.
- MenuRender: `notify` (default) or `overlay` (experimental on-screen panel, see above).
- GainRates_H / GainValues_H: Horizontal (yaw) gain curve. The rates are breakpoints and the values are the gain applied at each breakpoint. Higher values mean stronger horizontal aiming.
- GainRates_V / GainValues_V: Same idea as the horizontal curve, but for vertical (pitch) aiming.
- LowPassAlpha: Smoothing strength while the controller is actively moving. Higher values make the response feel smoother.
- DampingFactor: How quickly the output returns to center when the gyro is inside the dead zone. Lower values feel snappier; higher values feel softer.
- SaturationStrength: Controls how quickly the output approaches its maximum. Higher values make the response feel more aggressive at the edges.
- InvertX / InvertY: Reverse the sign of the corresponding axis if aiming feels inverted.
- YawFromZ: Uses the Z gyro axis for horizontal aiming instead of the default axis. Turn this on if horizontal motion feels wrong.
- YawTiltWeight: Blends in some contribution from the non-primary yaw axis. Useful if aiming feels too narrow or too axis-locked.
- DriftCorrectionEnabled: Enables the plugin's automatic drift-correction behavior.
- BiasAlpha: How quickly the plugin learns a steady bias offset. Smaller values change it more gradually.
- BiasMaxCorrectionStep: Caps how much correction can be applied per sample.
- BiasStationarySamples: How many quiet samples are needed before bias correction becomes confident.
- BiasDeltaEmaAlpha: Smoothing for the stillness detector that looks at sample-to-sample gyro change.
- BiasStillnessDeltaThreshold: How much change is considered still enough.
- BiasStillnessMagnitudeThreshold: How close the signal magnitude must be to the expected resting value before the plugin considers the controller still.
- BiasSettleSamples: How long the plugin waits after a transition before it starts applying bias correction aggressively.
- BiasDriftAccumThreshold: Threshold for deciding when a small, sustained drift should be corrected.
- SensitivityH / SensitivityV: Overall multiplier for horizontal and vertical response.
- FlickMagThreshold: Threshold for detecting a fast flick. Once crossed, the plugin briefly reduces rebound.
- FlickSuppressionSamples: How long the post-flick suppression lasts.
- FlickSuppressionDeadzoneScale: Makes the dead zone wider after a flick to reduce kickback.
- FlickSuppressionGainCap: Caps the gain briefly after a flick so the camera does not overshoot.

### Per-title overrides

Create a section with the game's title ID to override the default values for one title only. For example:

```ini
[CUSA00001]
GainRates_H = 0.02 0.05 0.15 0.40 1.00 100.0
GainValues_H = 80 55 40 30 20
GainRates_V = 0.02 0.05 0.15 0.40 1.00 100.0
GainValues_V = 80 55 40 30 20
```

## Troubleshooting

- If aiming feels too sensitive, increase DeadZone or lower the gain values.
- If aiming feels too weak, lower DeadZone or raise the gain values.
- If horizontal movement feels reversed, try InvertX or YawFromZ.
- If the camera drifts, try enabling or tuning the bias-related settings.
- If the plugin does not seem to work, make sure the PRX is loaded by GoldHEN and that the config file is present at /data/GoldHEN/gyroaim.ini.

## For developers

Build and maintenance notes live in AGENTS.md.
