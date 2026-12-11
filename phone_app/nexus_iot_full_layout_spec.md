# NEXUS IOT — BẢN TỔNG HỢP LAYOUT & PROMPT THIẾT KẾ GIAO DIỆN ĐẦY ĐỦ
*(Dùng để đưa vào Google Stitch / Figma AI / v0 / Cursor bên ngoài để sinh giao diện chuẩn thương mại, sau đó đưa lại vào project Android)*

---

## 1. PROMPT COPY-PASTE TRỰC TIẾP VÀO CÔNG CỤ THIẾT KẾ (GOOGLE STITCH / AI UI)

### Bản Tiếng Anh (Khuyên dùng cho Google Stitch để ra UI chuẩn nhất)
```text
Design a sleek, commercial-grade Smart Home IoT Android application named "Nexus IoT" (Precision Smart Living) for controlling ESP32-C3 RGB Smart Lights via Cloud & Local LAN.

Visual Style: "Nexus IoT Precision" — Clean High-Contrast Modern Tech UI.
- Background: Soft Ice Surface (#F8F9FF).
- Cards & Containers: Pure White (#FFFFFF) with 16dp-20dp rounded corners, 1dp subtle border (#E2E8F0), soft elevation shadow, and secondary tinted surfaces (#EFF4FF).
- Accents: Photon Teal/Cyan (#00687A primary, #00A3BF accent), Emerald Green (#10B981) for Eco/Online status, Impulse Blue (#0051D5), Amber (#F59E0B) for warm lighting.
- Typography: Clean geometric sans-serif (Inter / Plus Jakarta Sans) for titles and labels; Monospace (JetBrains Mono) for HEX codes, wattage, and telemetry values.
- Important UX Rule: Keep text concise and scannable like Xiaomi Home / Google Home / Philips Hue. Use compact circular icon buttons and tactile toggle switches instead of long text descriptions.

Screens to generate:

1. Master Home Dashboard (Devices, Schedules, Scenes, Profile tabs):
   - Top status bar with App Logo, "Nexus IoT", active node badge ("ONLINE • LOCAL LAN"), and circular "+ Add Device" button (QR / BLE / SoftAP).
   - Room filter pills ("Tất cả", "Phòng khách", "Phòng ngủ", "Bếp").
   - Quick Scene horizontal chips ("Đi làm", "Đọc sách", "Giải trí", "Đi ngủ").
   - 2-column grid of Smart Light cards showing bulb icon, room name, power switch, and current brightness/color indicator.

2. Smart Light Control Screen (Main Device Detail Screen):
   - Top Bar: Back button, Device Title ("Đèn RGB Phòng Khách"), Connection badge ("● TRỰC TUYẾN • LAN"), and top-right info icon.
   - Card 1 — Hero Power & Voice Card:
     * Centered 96dp circular tactile Power Button with glowing teal ring when ON.
     * Top-right corner of the card: a compact 40dp circular Microphone Icon Button (for instant Voice Assistant commands / Google Assistant / Alexa).
     * Status title ("ĐANG BẬT") and concise live power readout ("Tiêu thụ: 9.6W • Hiệu suất: 92%").
   - Card 2 — 360° Toroidal RGB Color Wheel & Saturation:
     * Header with title "Vòng màu RGB" and HEX pill badge ("● #00F0FF").
     * 220dp circular HSV color wheel with an 80dp center preview circle showing current HEX color.
     * Smooth Saturation slider (0–100%) below the wheel.
   - Card 3 — Mood Presets Row:
     * Horizontal scrollable pill chips with color dots: "Daylight", "Warm White", "Ocean Blue", "Sunset", "Neon Party".
   - Card 4 — Brightness & Color Temperature (CCT):
     * Brightness slider (0–100%) with low/high sun icons and percentage badge.
     * Color Temperature (CCT) gradient slider (2700K Warm to 6500K Cool) with Kelvin badge.
   - Card 5 — Dynamic Light Effects:
     * Compact horizontal chips: "✨ Thở (Breathing)", "⚡ Chớp tắt", "🌈 Cầu vồng", "💡 Tĩnh".
   - Card 6 — Smart Toggles (Sleep Timer & Eco Power Save):
     * Row 1 (Auto-Off Timer): Clock icon, title "Hẹn giờ tắt", subtitle "Tự động tắt sau 45 phút", and a right-aligned toggle switch.
     * Row 2 (Eco Power Save Mode): Green leaf icon, title "Tiết kiệm năng lượng", dynamic subtitle "Đang bật • Light Sleep (10MHz)" or "Hiệu năng cao • 80MHz", and a right-aligned toggle switch.
   - Card 7 — Bottom 5-Circle Quick Action Dock:
     * A single horizontal row of 5 compact 46dp circular icon buttons with 1-word labels underneath:
       1. Mic icon -> "Giọng nói" (Google Assistant / Alexa / Voice commands)
       2. Pulse chart icon -> "Insights" (ESP Insights Telemetry: CPU, Heap, RSSI)
       3. Cloud download icon -> "OTA" (Firmware Update)
       4. Share nodes icon -> "Chia sẻ" (Family & Member sharing)
       5. Info icon -> "Thiết bị" (Node MAC, IP, Local Control status)
```

---

### Bản Tiếng Việt (Nếu công cụ bên ngoài dùng tiếng Việt)
```text
Thiết kế giao diện ứng dụng điều khiển nhà thông minh thương mại tên "Nexus IoT" (tương tự Google Home / Xiaomi Mi Home / Philips Hue) cho đèn thông minh ESP32-C3.
Yêu cầu thẩm mỹ:
- Tông màu sáng hiện đại: Nền #F8F9FF, thẻ trắng #FFFFFF bo góc 16dp-20dp, viền mảnh #E2E8F0, màu nhấn Xanh Teal (#00687A / #00A3BF) và Xanh lá Eco (#10B981).
- Giao diện tối giản, ít chữ, ưu dùng các nút tròn nhỏ (circular icon buttons) và công tắc gạt (Switch). Tuyệt đối không ghi chữ "Tuần..." hay mô tả lý thuyết dài dòng.

Cấu trúc màn hình Chi tiết Đèn Thông Minh (`content_esp_device.xml`):
1. Thẻ Header thiết bị: Icon đèn RGB, tên đèn ("Đèn RGB Phòng Khách"), nhãn trạng thái ("● ĐÃ KẾT NỐI • LAN").
2. Thẻ Nguồn chính (Hero Power Card):
   - Nút nguồn tròn lớn 96dp ở chính giữa.
   - Góc trên bên phải của thẻ có 1 nút tròn nhỏ 40dp hình Micro (🎙️) để gọi nhanh trợ lý giọng nói Google Assistant / Alexa.
   - Bên dưới nút nguồn hiển thị trạng thái "ĐANG BẬT (ON)" và dòng công suất ngắn gọn "Tiêu thụ: 9.6W • Hiệu suất: 92%".
3. Thẻ Vòng màu RGB & Độ bão hòa:
   - Vòng tròn chọn màu 220dp, ở tâm hiển thị mã HEX (#00F0FF).
   - Thanh trượt chỉnh Độ bão hòa màu (Saturation 0–100%).
4. Thẻ Màu sắc có sẵn (Mood Presets): Các chip nằm ngang gồm Daylight, Warm White, Ocean Blue, Sunset, Neon Party.
5. Thẻ Độ sáng (Brightness 0–100%) & Nhiệt độ màu (CCT 2700K–6500K).
6. Thẻ Hiệu ứng ánh sáng: Thở (Breathing), Chớp tắt (Strobe), Cầu vồng (Cycle), Tĩnh (Static).
7. Thẻ Hẹn giờ tắt: Icon đồng hồ + "Hẹn giờ tắt" + phụ đề "Tự động tắt sau 45 phút" + công tắc gạt Switch.
8. Thẻ Tiết kiệm năng lượng (Eco Mode): Icon chiếc lá xanh + "Tiết kiệm năng lượng" + phụ đề ngắn "Hiệu năng cao • 80MHz" (khi tắt) hoặc "Đang bật • Light Sleep (10MHz)" (khi bật) + công tắc gạt Switch.
9. Thanh 5 nút tròn tiện ích nhanh ở dưới cùng (Quick Action Dock):
   - 5 vòng tròn 46dp xếp ngang đều nhau, bên dưới mỗi vòng tròn chỉ có nhãn ngắn 1–2 chữ:
     (1) 🎙️ Giọng nói  |  (2) 📊 Insights  |  (3) ☁️ OTA  |  (4) 🔗 Chia sẻ  |  (5) ℹ️ Thiết bị
```

---

## 2. DANH SÁCH ID BẮT BUỘC GIỮ NGUYÊN ĐỂ GHÉP VÀO CODE JAVA (`EspDeviceActivity.java`)

Khi bạn xuất layout từ công cụ thiết kế hoặc bảo mình áp dụng mẫu thiết kế mới vào app, các thành phần tương tác chính cần gắn đúng các `android:id` dưới đây để mọi tính năng điều khiển mạch ESP32-C3 chạy ngay lập tức:

| Nhóm chức năng | Tên View ID (`@+id/...`) | Loại View | Chức năng thực tế đã nối trong code |
| :--- | :--- | :--- | :--- |
| **Trạng thái kết nối** | `rl_node_status`, `tv_device_status`, `tv_online_badge`, `iv_secure_local` | `RelativeLayout`, `TextView`, `ImageView` | Hiển thị trạng thái Online / Offline / Local Control (mDNS LAN) |
| **Header thiết bị** | `tv_detail_name`, `tv_detail_chip_status`, `tv_detail_sub` | `TextView` | Tên thiết bị, chip kết nối, thông tin phụ |
| **Nguồn & Giọng nói nhanh** | `iv_hero_power`, `tv_hero_power_status`, `tv_hero_power_sub`, `btn_hero_voice` | `ImageView`, `TextView`, `ImageView` | Bật/tắt đèn chính, hiển thị công suất tiêu thụ, nút tròn mở nhanh Trợ lý giọng nói |
| **Vòng màu RGB & Saturation** | `detail_color_picker`, `tv_wheel_hex`, `tv_wheel_center_hex`, `sb_detail_saturation` | `ColorPicker`, `TextView`, `TickSeekBar` | Chỉnh màu Hue (0–360°), mã màu HEX, độ bão hòa (0–100%) |
| **Mood Presets** | `chip_mood_daylight`, `chip_mood_warm`, `chip_mood_ocean`, `chip_mood_sunset`, `chip_mood_party` | `View` / `LinearLayout` | Chọn nhanh 5 chế độ màu thiết lập sẵn |
| **Độ sáng & Nhiệt độ màu** | `sb_detail_brightness`, `tv_brightness_percent`, `sb_detail_cct`, `tv_cct_badge` | `TickSeekBar`, `TextView` | Chỉnh Brightness (0–100%) và nhiệt độ màu CCT (2700K–6500K) |
| **Hiệu ứng đèn** | `chip_effect_breath`, `chip_effect_flash`, `chip_effect_rainbow`, `chip_effect_static` | `TextView` | Chuyển đổi hiệu ứng nháy / thở / cầu vồng |
| **Hẹn giờ tắt** | `switch_detail_timer` | `SwitchCompat` | Bật/tắt hẹn giờ tự động tắt đèn |
| **Tiết kiệm năng lượng (Eco)** | `card_eco_power`, `switch_eco_mode`, `tv_pm_mode_badge` | `MaterialCardView`, `SwitchCompat`, `TextView` | Công tắc bật/tắt chế độ tiết kiệm điện (`Light Sleep 10MHz` ↔ `80MHz`) |
| **5 nút tròn tiện ích dưới cùng** | `card_menu_voice`, `card_optimization_insights`, `card_menu_ota`, `card_menu_share`, `card_menu_info` | `View` / `LinearLayout` | 5 nút tròn: **Giọng nói**, **Insights**, **OTA**, **Chia sẻ**, **Thiết bị** |

---

## 3. MÃ NGUỒN XML HIỆN TẠI CỦA MÀN HÌNH ĐIỀU KHIỂN (`content_esp_device.xml`)
*(Bạn có thể copy đoạn XML này đưa cho công cụ bên ngoài nếu muốn nó chỉnh sửa trực tiếp trên cấu trúc XML có sẵn)*

File gốc nằm tại: [content_esp_device.xml](file:///c:/He%20Thong%20Nhung/book-esp32c3-iot-projects-main/book-esp32c3-iot-projects-main/phone_app/app_android/app/src/main/res/layout/content_esp_device.xml)

```xml
<!-- Khu vực Công tắc Tiết kiệm năng lượng & Thanh 5 nút tròn tiện ích nhanh -->
<!-- 8B. Clean Eco Power Saving Toggle Card -->
<com.google.android.material.card.MaterialCardView
    android:id="@+id/card_eco_power"
    android:layout_width="match_parent"
    android:layout_height="wrap_content"
    android:layout_marginTop="6dp"
    android:layout_marginBottom="8dp"
    card_view:cardBackgroundColor="@color/surface_container"
    card_view:cardCornerRadius="16dp"
    card_view:cardElevation="2dp"
    card_view:strokeColor="@color/color_border"
    card_view:strokeWidth="1dp">

    <RelativeLayout
        android:layout_width="match_parent"
        android:layout_height="wrap_content"
        android:padding="16dp">

        <ImageView
            android:id="@+id/iv_eco_icon"
            android:layout_width="24dp"
            android:layout_height="24dp"
            android:layout_alignParentStart="true"
            android:layout_centerVertical="true"
            android:src="@drawable/ic_eco_leaf" />

        <LinearLayout
            android:layout_width="wrap_content"
            android:layout_height="wrap_content"
            android:layout_centerVertical="true"
            android:layout_marginStart="12dp"
            android:layout_marginEnd="8dp"
            android:layout_toStartOf="@id/switch_eco_mode"
            android:layout_toEndOf="@id/iv_eco_icon"
            android:orientation="vertical">

            <TextView
                android:layout_width="wrap_content"
                android:layout_height="wrap_content"
                android:text="Tiết kiệm năng lượng"
                android:textColor="@color/color_text"
                android:textSize="15sp"
                android:textStyle="bold" />

            <TextView
                android:id="@+id/tv_pm_mode_badge"
                android:layout_width="wrap_content"
                android:layout_height="wrap_content"
                android:layout_marginTop="2dp"
                android:text="Hiệu năng cao • 80MHz"
                android:textColor="@color/color_text_secondary"
                android:textSize="12sp" />
        </LinearLayout>

        <androidx.appcompat.widget.SwitchCompat
            android:id="@+id/switch_eco_mode"
            android:layout_width="wrap_content"
            android:layout_height="wrap_content"
            android:layout_alignParentEnd="true"
            android:layout_centerVertical="true"
            app:thumbTint="@color/colorPrimary"
            app:trackTint="@color/color_border" />
    </RelativeLayout>
</com.google.android.material.card.MaterialCardView>

<!-- 9. Compact Circular Quick-Action Bar (5 nút tròn) -->
<com.google.android.material.card.MaterialCardView
    android:layout_width="match_parent"
    android:layout_height="wrap_content"
    android:layout_marginTop="6dp"
    android:layout_marginBottom="16dp"
    card_view:cardBackgroundColor="@color/surface_container"
    card_view:cardCornerRadius="18dp"
    card_view:cardElevation="2dp"
    card_view:strokeColor="@color/color_border"
    card_view:strokeWidth="1dp">

    <LinearLayout
        android:layout_width="match_parent"
        android:layout_height="wrap_content"
        android:baselineAligned="false"
        android:gravity="center"
        android:orientation="horizontal"
        android:paddingTop="14dp"
        android:paddingBottom="14dp"
        android:weightSum="5">

        <!-- Circle 1: Voice Assistant -->
        <LinearLayout
            android:id="@+id/card_menu_voice"
            android:layout_width="0dp"
            android:layout_height="wrap_content"
            android:layout_weight="1"
            android:gravity="center"
            android:orientation="vertical">
            <FrameLayout
                android:layout_width="46dp"
                android:layout_height="46dp"
                android:background="@drawable/bg_circle_action">
                <ImageView
                    android:layout_width="22dp"
                    android:layout_height="22dp"
                    android:layout_gravity="center"
                    android:src="@drawable/ic_mic_voice" />
            </FrameLayout>
            <TextView
                android:layout_width="wrap_content"
                android:layout_height="wrap_content"
                android:layout_marginTop="6dp"
                android:text="Giọng nói"
                android:textColor="@color/color_text"
                android:textSize="11sp"
                android:textStyle="bold" />
        </LinearLayout>

        <!-- Circle 2: ESP Insights -->
        <LinearLayout
            android:id="@+id/card_optimization_insights"
            android:layout_width="0dp"
            android:layout_height="wrap_content"
            android:layout_weight="1"
            android:gravity="center"
            android:orientation="vertical">
            <FrameLayout
                android:layout_width="46dp"
                android:layout_height="46dp"
                android:background="@drawable/bg_circle_action">
                <ImageView
                    android:layout_width="22dp"
                    android:layout_height="22dp"
                    android:layout_gravity="center"
                    android:src="@drawable/ic_insights_pulse" />
            </FrameLayout>
            <TextView
                android:layout_width="wrap_content"
                android:layout_height="wrap_content"
                android:layout_marginTop="6dp"
                android:text="Insights"
                android:textColor="@color/color_text"
                android:textSize="11sp"
                android:textStyle="bold" />
        </LinearLayout>

        <!-- Circle 3: Firmware OTA -->
        <LinearLayout
            android:id="@+id/card_menu_ota"
            android:layout_width="0dp"
            android:layout_height="wrap_content"
            android:layout_weight="1"
            android:gravity="center"
            android:orientation="vertical">
            <FrameLayout
                android:layout_width="46dp"
                android:layout_height="46dp"
                android:background="@drawable/bg_circle_action">
                <ImageView
                    android:layout_width="22dp"
                    android:layout_height="22dp"
                    android:layout_gravity="center"
                    android:src="@drawable/ic_ota_cloud" />
            </FrameLayout>
            <TextView
                android:layout_width="wrap_content"
                android:layout_height="wrap_content"
                android:layout_marginTop="6dp"
                android:text="OTA"
                android:textColor="@color/color_text"
                android:textSize="11sp"
                android:textStyle="bold" />
        </LinearLayout>

        <!-- Circle 4: Share -->
        <LinearLayout
            android:id="@+id/card_menu_share"
            android:layout_width="0dp"
            android:layout_height="wrap_content"
            android:layout_weight="1"
            android:gravity="center"
            android:orientation="vertical">
            <FrameLayout
                android:layout_width="46dp"
                android:layout_height="46dp"
                android:background="@drawable/bg_circle_action">
                <ImageView
                    android:layout_width="22dp"
                    android:layout_height="22dp"
                    android:layout_gravity="center"
                    android:src="@drawable/ic_share_nodes" />
            </FrameLayout>
            <TextView
                android:layout_width="wrap_content"
                android:layout_height="wrap_content"
                android:layout_marginTop="6dp"
                android:text="Chia sẻ"
                android:textColor="@color/color_text"
                android:textSize="11sp"
                android:textStyle="bold" />
        </LinearLayout>

        <!-- Circle 5: Device Info -->
        <LinearLayout
            android:id="@+id/card_menu_info"
            android:layout_width="0dp"
            android:layout_height="wrap_content"
            android:layout_weight="1"
            android:gravity="center"
            android:orientation="vertical">
            <FrameLayout
                android:layout_width="46dp"
                android:layout_height="46dp"
                android:background="@drawable/bg_circle_action">
                <ImageView
                    android:layout_width="22dp"
                    android:layout_height="22dp"
                    android:layout_gravity="center"
                    android:src="@drawable/ic_node_info"
                    app:tint="@color/colorPrimary" />
            </FrameLayout>
            <TextView
                android:layout_width="wrap_content"
                android:layout_height="wrap_content"
                android:layout_marginTop="6dp"
                android:text="Thiết bị"
                android:textColor="@color/color_text"
                android:textSize="11sp"
                android:textStyle="bold" />
        </LinearLayout>
    </LinearLayout>
</com.google.android.material.card.MaterialCardView>
```
