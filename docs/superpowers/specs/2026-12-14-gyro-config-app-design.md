# Gyro Aim Config App — Design Document

## Intent & Why

Replace the in-game overlay menu with a **standalone PS4 homebrew application** (ELF) that provides a professional, full-featured configuration UI for the gyro-aim plugin. The GoldHEN plugin (`gyro_aim.prx`) remains responsible for runtime gyro processing in games; the app edits `gyroaim.ini` which the plugin reads at load.

**Why**: Overlay menus in games are limited (buffer format issues, flickering, hook instability). A standalone app gives full GPU rendering, proper UI/UX, and doesn't interfere with games.

---

## Goals

- [ ] Standalone PS4 homebrew ELF (`gyro_config.elf` → `gyro_config.prx` for homebrew launcher)
- [ ] Full GNM-based UI: tabs, sliders, toggles, color pickers, live preview
- [ ] Edit ALL `GyroProfile` fields (sensitivity, curves, dead zones, drift correction, flick suppression, stick drift, menu bindings)
- [ ] **Remappable activation button** (currently R2/L2 - user wants to change this)
- [ ] Live gyro test panel: shows raw gyro, bias, output stick values in real-time
- [ ] Save/load `gyroaim.ini` (default + per-title sections)
- [ ] **Auto-detect installed PS4 games** (scan `/user/home/*/` for title IDs)
- [ ] **Read game metadata** (param.sfo for title name, icon0.png for icon)
- [ ] **Auto-install plugin to selected game**: when user picks a game, automatically add plugin entry to that game's config (creates `[TITLE_ID]` section in gyroaim.ini + adds to GoldHEN plugins.ini if needed)
- [ ] Works on PS4 9.00+ with GoldHEN
- [ ] GitHub Actions builds both PRX (plugin) and ELF (app)

## Non-Goals

- In-game overlay menu (replaced by this app)
- Web UI / HTTP server (separate feature)
- Running inside games (app is standalone, launches from homebrew menu)
- Anti-cheat evasion

## Anti-Goals (Failure Modes)

- App crashes on launch due to GNM init issues
- Config saved but plugin doesn't read it (path mismatch)
- UI too slow/laggy for real-time tuning
- GNM resource leaks (memory, command buffers)

---

## Constraints

- **Platform**: PS4 userland (OpenOrbis toolchain, FreeBSD 12)
- **Graphics**: GNM (low-level) or GNMX (higher-level wrapper) - GNMX preferred for productivity
- **Input**: libScePad for DS4 (gyro, accel, buttons, touchpad, lightbar)
- **Storage**: `/data/GoldHEN/gyroaim.ini` (same path plugin uses)
- **Build**: GitHub Actions with illusion0001 toolchain + GoldHEN SDK
- **Homebrew entry**: `sceSysmoduleLoadModule(SCE_SYSMODULE_UI)` + `sceSystemServiceLaunchWebBrowser` pattern OR standard ELF with `main()` for homebrew launcher (e.g., Mira, GoldHEN's built-in launcher)

---

## Approaches Considered

| Approach | Trade-offs | Decision |
|----------|------------|----------|
| **GNMX + custom UI** | Full control, professional look, steep learning curve, manual resource management | ✅ **Chosen** - user explicitly requested "custom GNM rendering" |
| **Dear ImGui + GNM backend** | Mature widget set, less custom code, needs imgui_impl_gnm port | ❌ Extra porting work; custom UI fits "full design" request better |
| **libdebugfont only** | Simple, fast, but looks like debug tool | ❌ User wants "full design" |
| **Web UI (plugin HTTP server)** | Zero client code, configure from phone | ❌ Separate feature; user wants native app |

**Chosen**: Custom GNMX-based UI framework with immediate-mode or retained-mode widgets.

---

## Architecture

### Repository Structure (Extended)

```
gyroscope-plugin/
├── plugin/                    # GoldHEN plugin (existing)
│   ├── source/
│   │   ├── main.c            # plugin_load/unload, scePad hooks
│   │   ├── gyro.c/.h         # All gyro processing logic
│   │   ├── config.c/.h       # INI parsing
│   │   ├── overlay*.c        # REMOVE (replaced by app)
│   │   └── menu.c            # REMOVE (replaced by app)
│   └── Makefile              # Builds gyro_aim.prx
│
├── app/                       # NEW: Homebrew config app
│   ├── source/
│   │   ├── main.c            # App entry, GNM init, main loop
│   │   ├── gnmx_init.c/.h    # GNMX boilerplate (device, queues, cmd buffers)
│   │   ├── ui/
│   │   │   ├── ui.h          # Widget API (begin/end, slider, toggle, tab, etc.)
│   │   │   ├── ui_draw.c     # GNMX draw calls for widgets
│   │   │   ├── ui_input.c    # DS4/touchpad input handling
│   │   │   ├── widgets.c     # Slider, toggle, combo, color picker, text input
│   │   │   └── layout.c      # Auto-layout (flex/grid)
│   │   ├── config_ui.c       # Binds GyroProfile fields to widgets
│   │   ├── ini_rw.c          # Read/write gyroaim.ini (shared with plugin)
│   │   ├── gyro_preview.c    # Live gyro test panel (reads DS4 sensors)
│   │   └── font.c/.h         # Font rendering (SDF or atlas)
│   ├── include/
│   ├── shaders/              # GNM shader sources (.psl/.vsl)
│   │   ├── ui_vertex.pssl
│   │   ├── ui_fragment.pssl
│   │   └── text_fragment.pssl
│   ├── assets/               # Font atlas, icons, textures
│   └── Makefile              # Builds gyro_config.elf → gyro_config.prx
│
├── shared/                    # NEW: Code shared between plugin + app
│   ├── gyro_profile.h        # GyroProfile struct (single source of truth)
│   ├── gyro_profile.c        # defaults, validation
│   ├── ini_parser.h/.c       # INI read/write (shared)
│   └── pad_defs.h            # Button bitmask constants
│
├── .github/workflows/
│   ├── build-plugin.yml      # Builds gyro_aim.prx
│   └── build-app.yml         # Builds gyro_config.prx
│
└── docs/
```

### Data Flow

```
┌─────────────────────────────────────────────────────────────────┐
│                        GYRO_CONFIG.APP (ELF)                    │
│  ┌─────────────┐  ┌─────────────┐  ┌─────────────┐             │
│  │   UI Tabs   │  │ Live Preview│  │  Save/Load  │             │
│  │ - General   │  │ - Raw gyro  │  │  gyroaim.ini│             │
│  │ - Response  │  │ - Bias      │  │  [default]  │             │
│  │ - Drift     │  │ - Output    │  │  [TITLE_ID] │             │
│  │ - Flick     │  │ - Stick     │  └──────┬──────┘             │
│  │ - Stick     │  └─────────────┘         │                    │
│  │ - Bindings  │                          ▼                    │
│  │ - Games     │              /data/GoldHEN/gyroaim.ini        │
│  └─────────────┘                          │                    │
│         │                                  │                    │
│         ▼                                  │                    │
│  ┌─────────────────────────────────────┐   │                    │
│  │      GAME DETECTION MODULE          │   │                    │
│  │  - Scan /user/home/*/ for title IDs │   │                    │
│  │  - Read param.sfo (title name)      │   │                    │
│  │  - Read icon0.png (game icon)       │   │                    │
│  │  - On select: auto-create [TITLE_ID]│   │                    │
│  │    section in gyroaim.ini           │   │                    │
│  │  - Optionally add to plugins.ini    │   │                    │
│  └─────────────────────────────────────┘   │                    │
└─────────────────────────────────────────────────────────────────┘
                                                    │
                                                    │ (file read at plugin_load)
                                                    ▼
┌─────────────────────────────────────────────────────────────────┐
│                      GYRO_AIM.PRX (Plugin)                      │
│  ┌─────────────┐  ┌─────────────┐  ┌─────────────┐             │
│  │ scePad Hook │  │ gyro_process│  │  Lightbar   │             │
│  │ (R2/L2/Btn) │──▶│ _sample()   │──▶│  Feedback   │             │
│  └─────────────┘  └─────────────┘  └─────────────┘             │
│         │                │                                       │
│         ▼                ▼                                       │
│  Reads gyroaim.ini  Mutates rightStick                           │
└─────────────────────────────────────────────────────────────────┘
```

---

## UI Design (Custom GNMX)

### Visual Style
- **Dark theme**: `#1A1A2E` background, `#2D2D44` panels, `#E0E0E0` text
- **Accent**: `#BB86FC` (purple) for selection, `#03DAC6` (teal) for active values
- **Typography**: Inter or Roboto via SDF font atlas (scalable, crisp at any resolution)
- **Rounded panels**: 8px radius, subtle drop shadow
- **Animations**: 150ms ease-out for tab switches, slider drag, panel expand

### Tabs & Layout

```
┌────────────────────────────────────────────────────────────┐
│  GYRO AIM CONFIG                        [Save] [Reload]    │
├──────┬──────┬───────┬──────┬──────┬────────┬──────────────┤
│General│Response│Drift│Flick│Stick│Binding│  Live Preview  │
├──────┴──────┴───────┴──────┴──────┴────────┴──────────────┤
│                                                              │
│  [Tab content: scrollable panel with grouped sections]      │
│                                                              │
│  ┌─ Activation ────────────────────────────────────────┐   │
│  │ Trigger Button:  [ L2 ▼ ]   Threshold: [████░░░░] 250│   │
│  │ Toggle Combo:    [ L3+R3 ▼ ]                         │   │
│  └──────────────────────────────────────────────────────┘   │
│                                                              │
│  Live Preview:  Raw Gyro: [X: 0.00  Y: 0.00  Z: 0.00]      │
│                 Bias:     [X: 0.01  Y: -0.02 Z: 0.00]      │
│                 Output:   [Stick X: 128  Y: 128]            │
│                 [▮▮▮▮▮▯▯▯▯▯] Magnitude: 0.0 rad/s           │
│                                                              │
└────────────────────────────────────────────────────────────┘
```

### Widget Set (Minimum Viable)

| Widget | Use Case |
|--------|----------|
| `ui_tab_bar()` | Top-level tabs |
| `ui_section(label)` | Collapsible group |
| `ui_slider_float(label, value, min, max, format)` | Sensitivity, dead zone, thresholds |
| `ui_slider_int(label, value, min, max)` | Samples, thresholds |
| `ui_toggle(label, bool*)` | On/off flags |
| `ui_combo(label, items[], selected*)` | Button combos, enum choices |
| `ui_button_combo_editor(label, mask*)` | **Custom**: multi-button picker (R1+LEFT, etc.) |
| `ui_gain_curve_editor()` | **Custom**: visual curve with draggable points |
| `ui_text_input(label, buffer, max)` | Title ID, custom paths |
| `ui_live_preview()` | **Custom**: real-time gyro visualization |

### Input Handling

- **Left stick / D-pad**: Navigate focus
- **Cross (X)**: Activate/Edit focused widget
- **Circle (O)**: Back/Cancel/Close popup
- **Touchpad**: Mouse-like pointer (optional, for sliders)
- **Options**: Quit app (with "unsaved changes?" prompt)
- **R1/L1**: Tab switching

---

## Shared Code: `gyro_profile.h`

Single source of truth for `GyroProfile` struct, defaults, and validation. Both plugin and app include this.

```c
// shared/gyro_profile.h
typedef struct GyroProfile {
    // Core
    bool enabled;
    float dead_zone;
    int dead_zone_bias;
    float dead_zone_bias_ramp_scale;
    int trigger_threshold;           // 0-255 (L2/R2 analog)
    
    // Activation button remapping (NEW)
    int activation_button_mask;      // SCE_PAD_BUTTON_* bitmask (default R2)
    int activation_type;             // 0=trigger analog, 1=digital button
    
    // Gain curve (single unified curve)
    float gain_rates_h[MAX_GAIN_POINTS];
    float gain_values_h[MAX_GAIN_POINTS];
    int gain_count_h;
    
    // Response shaping
    float lowpass_alpha;
    float damping_factor;
    float saturation_strength;
    bool invert_x, invert_y;
    bool yaw_from_z;
    float yaw_tilt_weight;
    float sensitivity_h, sensitivity_v;
    
    // Drift correction
    bool drift_correction_enabled;
    float bias_alpha, bias_max_correction_step;
    int bias_stationary_samples;
    float bias_delta_ema_alpha, bias_stillness_delta_threshold;
    float bias_stillness_magnitude_threshold;
    int bias_settle_samples;
    float bias_drift_accum_threshold, bias_max_total_deviation;
    
    // Flick suppression
    float flick_mag_threshold;
    int flick_suppression_samples;
    float flick_suppression_deadzone_scale, flick_suppression_gain_cap;
    
    // Stick drift
    bool stick_drift_correction_enabled;
    float stick_center_alpha, stick_center_max_correction_step;
    int stick_stationary_samples;
    float stick_delta_ema_alpha, stick_stillness_delta_threshold;
    float stick_max_plausible_drift, stick_center_max_deviation;
    
    // Menu bindings (for plugin's in-game hotkey - optional)
    bool menu_enabled;
    int menu_buttons, menu_select_buttons, menu_back_buttons;
    int menu_render;
} GyroProfile;
```

---

## Build System

### Plugin Makefile (`plugin/Makefile`)
- Output: `build/prx_final/gyro_aim.prx`
- Links: GoldHEN SDK, `-lScePad`, `-lkernel`
- No GNM, no UI code

### App Makefile (`app/Makefile`)
- Output: `build/app/gyro_config.elf` → `gyro_config.prx` (homebrew)
- Links: GNMX, `-lScePad`, `-lSceGnmDriver`, `-lSceSysmodule`, `-lkernel`
- Compiles shaders via `psslc` (PS4 shader compiler)
- Packages as homebrew PRX with proper `sce_sys/param.sfo`

### GitHub Actions

Two workflows:
1. `build-plugin.yml` → `gyro_aim-prx-release` artifact
2. `build-app.yml` → `gyro_config-prx-release` artifact

Both use same toolchain/SDK setup.

---

## Implementation Phases

### Phase 1: Foundation (Week 1)
- [ ] Create `app/` directory structure
- [ ] GNMX initialization boilerplate (device, queues, cmd buffers, flip)
- [ ] Shader compilation pipeline (psslc in CI)
- [ ] Basic render loop (clear → draw UI → present)
- [ ] Font atlas generation (SDF from TTF) + text rendering shader

### Phase 2: UI Framework (Week 1-2)
- [ ] Immediate-mode UI API (`ui_begin()`, `ui_end()`, widgets)
- [ ] Input handling (focus navigation, DS4 + touchpad)
- [ ] Core widgets: slider, toggle, combo, section, tab bar
- [ ] Layout system (auto-width, scrolling panels)
- [ ] Visual polish: colors, rounding, shadows, animations

### Phase 3: Config Binding (Week 2)
- [ ] `shared/gyro_profile.h/.c` - single source of truth
- [ ] `shared/ini_parser.h/.c` - read/write gyroaim.ini
- [ ] `config_ui.c` - maps every GyroProfile field to widgets
- [ ] Gain curve editor widget (draggable points, real-time preview)
- [ ] **Button combo editor** - visual multi-button picker for activation/toggle/menu

### Phase 4: Live Preview (Week 2-3)
- [ ] `gyro_preview.c` - reads DS4 gyro/accel via `scePadReadStateExt`
- [ ] Runs same `gyro_process_sample()` logic (shared from plugin)
- [ ] Real-time display: raw gyro, bias, yaw/pitch, output stick
- [ ] Visual magnitude bar + direction indicator

### Phase 5: Integration & Polish (Week 3)
- [ ] Save/Load with backup (`gyroaim.ini.bak`)
- [ ] Per-title section management (detect current title ID via `sys_sdk_proc_info`)
- [ ] Unsaved changes warning on quit
- [ ] Lightbar feedback in app (color = current tab)
- [ ] GitHub Actions for both builds
- [ ] Test on real PS4

---

## Open Questions for Review

1. **GNM vs GNMX**: GNMX is higher-level but less documented. GNM is raw but more control. Recommendation: **GNMX** for faster dev.
2. **Font**: SDF atlas from TTF (Inter/Roboto) vs bitmap font. SDF scales better. Need `psslc` for SDF shader.
3. **Homebrew packaging**: Standard ELF with `param.sfo` for GoldHEN/Mira launcher, or `eboot.bin` format?
4. **Shared gyro logic**: Plugin's `gyro.c` has `gyro_process_sample()` - should app link it directly (duplicate) or call via IPC? **Link directly** - simpler, same behavior.
5. **Activation button remapping**: Plugin currently uses L2 analog (`trigger_threshold`). User wants to change to any button. Need to add `activation_button_mask` + `activation_type` (analog vs digital) to profile and handle in plugin.

---

## Approval

**This design covers:**
- Intent, goals, anti-goals
- Architecture (plugin + app, shared code)
- UI design (tabs, widgets, visual style)
- Data structures (single-source GyroProfile)
- Build system (two Makefiles, two CI workflows)
- 5-phase implementation plan

**Ready for plan generation?** Once approved, I'll invoke `superpowers:writing-plans` to create the detailed task breakdown.