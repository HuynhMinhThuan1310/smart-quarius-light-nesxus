import os

layout_dir = r"C:\He Thong Nhung\book-esp32c3-iot-projects-main\book-esp32c3-iot-projects-main\phone_app\app_android\app\src\main\res\layout"
output_path = r"C:\He Thong Nhung\book-esp32c3-iot-projects-main\book-esp32c3-iot-projects-main\phone_app\nexus_iot_stitch_spec.md"

key_files = [
    'activity_splash.xml',
    'fragment_login.xml',
    'fragment_signup.xml',
    'activity_esp_main.xml',
    'fragment_devices.xml',
    'item_node.xml',
    'activity_esp_device.xml',
    'content_esp_device.xml',
    'item_param_switch.xml',
    'item_param_hue.xml',
    'item_param.xml',
    'activity_add_device.xml',
    'activity_bleprovision_landing.xml',
    'item_ble_scan.xml',
    'activity_wifi_config.xml',
    'activity_account.xml'
]

doc = """# PROJECT: NEXUS IOT - PRECISION SMART HOME CONTROL SYSTEM
## DESIGN SYSTEM SPECIFICATION FOR GOOGLE STITCH & NATIVE ANDROID

---

### 1. GOOGLE STITCH PROMPT (Copy-paste this directly into Stitch prompt field)
```text
Design an atmospheric, precision-engineered Smart Home IoT Android application called "Nexus IoT" for ESP32-C3 / ESP RainMaker ecosystems.

Visual Style: Dark Glassmorphism merged with Futuristic Aerospace Instrumentation.
- Background: Deep Obsidian Ground (#0F131D, #0B0F19).
- Surfaces: Elevated frosted glass tiles (#111827 at 70% opacity, 1px hairline border rgba(255,255,255,0.08), backdrop blur). Active cards highlight with a top-to-bottom specular rim (#00F0FF to #6366F1).
- Key Accents: "Photon Cyan" (#00F0FF, #00DBE9) for active nodes and glows; "Flux Indigo" (#6366F1) for system automations; "Aura Violet" (#8B5CF6) for lighting scenes.
- Typography: Inter for clean UI titles and navigation; JetBrains Mono for hardware telemetry (Node IDs, MAC, IP, RSSI, voltage, percentages).

Screens to design:
1. Splash & Auth: Minimalist obsidian screen with pulsing photon-cyan geometric logo. Glassmorphic card for Login/Sign Up, biometric unlock, and Google OAuth pill button.
2. Master Dashboard: Top status header displaying active node count ("8 NODES ONLINE" with 8dp green pulse dot #10B981). 2-column grid of glassmorphic device cards (16dp rounded corners) with dynamic cyan glow on active lights, real-time telemetry tags, and tactile toggle switches. Floating glowing action button "+ Add Node".
3. Smart Light Control Center:
   - Central visual glowing bulb illustrating the active RGB color.
   - 52x30dp tactile power toggle with photon glow.
   - Smooth 48dp capsule brightness slider with gradient fill (#00F0FF to #6366F1) and live percentage readout (JetBrains Mono).
   - 360-degree toroidal radial color wheel (Hue picker) with frosted center well displaying HEX (#00F0FF) and dynamic Kelvin temperature.
4. Device Provisioning Flow:
   - Sonar radar scanning animation finding "PROV_ESP32" BLE peripherals.
   - Clean list of detected 2.4GHz Wi-Fi networks with signal dBm bars and monospaced password field.
5. Account & Family Sharing: Clean modular list for User Profile, Group Sharing, and ESP RainMaker cloud node management.
```

---

### 2. DESIGN TOKENS (NEXUS IOT DARK & LIGHT MODES)

#### Mode A: Nexus IoT (Atmospheric Dark Mode)
```yaml
name: Nexus IoT
colors:
  surface: '#0f131d'
  surface-dim: '#0f131d'
  surface-bright: '#353944'
  surface-container-lowest: '#0a0e18'
  surface-container-low: '#171b26'
  surface-container: '#1c1f2a'
  surface-container-high: '#262a35'
  surface-container-highest: '#313540'
  on-surface: '#dfe2f1'
  on-surface-variant: '#b9cacb'
  outline: '#849495'
  outline-variant: '#3b494b'
  surface-tint: '#00dbe9'
  primary: '#dbfcff'
  on-primary: '#00363a'
  primary-container: '#00f0ff'
  on-primary-container: '#006970'
  secondary: '#c0c1ff'
  on-secondary: '#1000a9'
  secondary-container: '#3131c0'
  tertiary: '#faf3ff'
  on-tertiary: '#3c0091'
  tertiary-container: '#e1d2ff'
  error: '#ffb4ab'
  background: '#0f131d'
  on-background: '#dfe2f1'
typography:
  display-numeric: { fontFamily: Inter, fontSize: 56px, fontWeight: 300, lineHeight: 64px, letterSpacing: -0.04em }
  headline-lg: { fontFamily: Inter, fontSize: 32px, fontWeight: 600, lineHeight: 40px, letterSpacing: -0.02em }
  headline-md: { fontFamily: Inter, fontSize: 20px, fontWeight: 600, lineHeight: 28px, letterSpacing: -0.01em }
  headline-sm: { fontFamily: Inter, fontSize: 16px, fontWeight: 600, lineHeight: 24px }
  body-lg: { fontFamily: Inter, fontSize: 16px, fontWeight: 400, lineHeight: 24px }
  body-md: { fontFamily: Inter, fontSize: 14px, fontWeight: 400, lineHeight: 20px }
  telemetry-data: { fontFamily: JetBrains Mono, fontSize: 13px, fontWeight: 500, lineHeight: 16px, letterSpacing: 0.02em }
  label-caps: { fontFamily: Inter, fontSize: 11px, fontWeight: 700, lineHeight: 14px, letterSpacing: 0.08em }
rounded:
  sm: 4px
  DEFAULT: 8px
  md: 12px
  lg: 16px
  xl: 24px
  full: 9999px
elevation-glass:
  tier-0: '#0F131D solid'
  tier-1: '#111827 at 70% opacity, backdrop blur 24px, 1px border rgba(255,255,255,0.08)'
  tier-2: '#1F2937 at 80% opacity, backdrop blur 32px, 1px border #00F0FF (40%) to #6366F1 (10%)'
  active-ion-glow: '0 0 24px rgba(0, 240, 255, 0.25)'
```

#### Mode B: Nexus IoT Precision (Clean High-Contrast Light Mode)
```yaml
name: Nexus IoT Precision
colors:
  surface: '#f8f9ff'
  surface-dim: '#cbdbf5'
  surface-bright: '#f8f9ff'
  surface-container: '#e5eeff'
  on-surface: '#0b1c30'
  primary: '#00687a'
  primary-container: '#00a3bf'
  secondary: '#0051d5'
  tertiary: '#006398'
  background: '#f8f9ff'
  on-background: '#0b1c30'
  active-ion-glow: '0 0 0 1px rgba(0, 163, 191, 0.35), 0 4px 16px -2px rgba(0, 163, 191, 0.18)'
```

---

### 3. COMPONENT BLUEPRINTS & TACTILE BEHAVIORS
- **Glowing Action Buttons:** Pill-shaped or 8dp rounded rectangle. Gradient background linear #00F0FF to #0EA5E9, text #0B0F19, drop glow `0px 0px 16px rgba(0, 240, 255, 0.4)`.
- **Tactile Toggle Switches:** 52x30dp capsule track. Inactive: #1F2937. Active: #00F0FF at 20% fill with a 1.5px border #00F0FF and ambient glow. Thumb: 24dp circle, solid #00F0FF with #FFFFFF center specular dot.
- **Capsule Sliders:** 48dp height capsule container for direct thumb scrubbing. Gradient fill from #00F0FF to #6366F1. Real-time percentage in JetBrains Mono.
- **Toroidal RGB Ring:** 360-degree radial ring with 24dp track. Frosted center well displaying selected Hex color and Kelvin temperature.
- **Glassmorphic Device Cards:** 16dp radius, 1px subtle border, 16dp internal padding. Left-aligned dynamic lightbulb icon; right-aligned tactile toggle; bottom telemetry dot (8dp green pulse) and status label.

---

### 4. ANDROID XML LAYOUTS ARCHITECTURE
The following sections contain the real native Android XML layouts mapping directly to the screens above.

"""

with open(output_path, 'w', encoding='utf-8') as out:
    out.write(doc)
    for f in key_files:
        fp = os.path.join(layout_dir, f)
        if os.path.exists(fp):
            out.write(f"\n\n#### Layout XML: `{f}`\n")
            out.write("```xml\n")
            with open(fp, 'r', encoding='utf-8') as src:
                out.write(src.read().strip())
            out.write("\n```\n")

print(f"Generated {output_path} successfully!")
