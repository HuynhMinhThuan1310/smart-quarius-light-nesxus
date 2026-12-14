// Copyright 2026 Smart Aquarium Light Nexus
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
//  SmartAquariumDeviceViewController.swift
//  ESPRainMaker
//

import AVFoundation
import Speech
import SwiftUI
import UIKit
import UserNotifications

// MARK: - Local Notification Helper (Works on Free Apple ID / Personal Team — No $99 APNs needed)

private enum NexusLocalNotifier {
    static var notifiedOtaJobIds: Set<String> = []
    static var notifiedAlgaeDateKey: String = ""

    static func requestPermissionIfNeeded() {
        UNUserNotificationCenter.current().requestAuthorization(options: [.alert, .sound, .badge]) { _, _ in }
    }

    static func send(id: String, title: String, body: String) {
        let center = UNUserNotificationCenter.current()
        center.requestAuthorization(options: [.alert, .sound, .badge]) { granted, _ in
            guard granted else { return }
            let content = UNMutableNotificationContent()
            content.title = title
            content.body = body
            content.sound = .default
            let trigger = UNTimeIntervalNotificationTrigger(timeInterval: 0.4, repeats: false)
            let req = UNNotificationRequest(identifier: id, content: content, trigger: trigger)
            center.add(req, withCompletionHandler: nil)
        }
    }
}

// MARK: - Nexus Adaptive Day/Night Theme Tokens (synced 1:1 with Android DayNight colors.xml)

private enum NexusColors {
    private static func dynamic(dark: UInt32, light: UInt32, darkAlpha: CGFloat = 1.0, lightAlpha: CGFloat = 1.0) -> Color {
        return Color(UIColor { trait in
            let hex = trait.userInterfaceStyle == .dark ? dark : light
            let alpha = trait.userInterfaceStyle == .dark ? darkAlpha : lightAlpha
            let r = CGFloat((hex >> 16) & 0xFF) / 255.0
            let g = CGFloat((hex >> 8) & 0xFF) / 255.0
            let b = CGFloat(hex & 0xFF) / 255.0
            return UIColor(red: r, green: g, blue: b, alpha: alpha)
        })
    }

    static let background = dynamic(dark: 0x0B101B, light: 0xF3F6FA)
    static let cardBackground = dynamic(dark: 0x151D2E, light: 0xFFFFFF)
    static let cardBorder = dynamic(dark: 0x24334C, light: 0xDCE6F2)
    static let divider = dynamic(dark: 0x24334C, light: 0xE2E8F0, darkAlpha: 0.7, lightAlpha: 0.9)

    static let heroGradStart = dynamic(dark: 0x0E2538, light: 0xE6F7FB)
    static let heroGradMid = dynamic(dark: 0x121E30, light: 0xF2FAFD)
    static let heroGradEnd = dynamic(dark: 0x141C2B, light: 0xFFFFFF)

    static let powerOnStart = Color(hex: 0x00F5FF)
    static let powerOnMid = Color(hex: 0x00D4EB)
    static let powerOnEnd = Color(hex: 0x0284C7)

    static let powerOffStart = dynamic(dark: 0x24314A, light: 0xE2E8F0)
    static let powerOffEnd = dynamic(dark: 0x151D2E, light: 0xCBD5E1)

    static let primary = dynamic(dark: 0x00E5FF, light: 0x0284C7)
    static let accentCyan = dynamic(dark: 0x00F0FF, light: 0x0369A1)
    static let chipActiveBg = dynamic(dark: 0x103647, light: 0xE0F2FE)
    static let chipInactiveBg = dynamic(dark: 0x1A2334, light: 0xF1F5F9)
    static let chipInactiveBorder = dynamic(dark: 0x2A3950, light: 0xCBD5E1)
    static let voiceCircleBg = dynamic(dark: 0x0D2F3F, light: 0xE0F2FE)
    static let dockBg = dynamic(dark: 0x121A2B, light: 0xFFFFFF, darkAlpha: 0.94, lightAlpha: 0.96)
    static let dockBorder = dynamic(dark: 0x2C3E5A, light: 0xCBD5E1)

    static let emerald = dynamic(dark: 0x34D399, light: 0x059669)
    static let emeraldBg = dynamic(dark: 0x0D3B2E, light: 0xDCFCE7)
    static let alertRed = dynamic(dark: 0xFF6B7F, light: 0xDC2626)

    static let textPrimary = dynamic(dark: 0xF1F5F9, light: 0x0F172A)
    static let textSecondary = dynamic(dark: 0xCBD5E1, light: 0x334155)
    static let textMuted = dynamic(dark: 0x94A3B8, light: 0x64748B)
    static let textLight = dynamic(dark: 0x64748B, light: 0x94A3B8)
}

private extension Color {
    init(hex: UInt32, alpha: Double = 1.0) {
        let r = Double((hex >> 16) & 0xFF) / 255.0
        let g = Double((hex >> 8) & 0xFF) / 255.0
        let b = Double(hex & 0xFF) / 255.0
        self.init(.sRGB, red: r, green: g, blue: b, opacity: alpha)
    }
}

// MARK: - Aquarium Modes & Effects Definitions

struct AquaChipOption: Identifiable, Equatable {
    let id: String
    let label: String
    let paramValue: String
}

private let aquariumModes: [AquaChipOption] = [
    AquaChipOption(id: "daylight", label: "☀️ Daylight", paramValue: "Daylight"),
    AquaChipOption(id: "plant", label: "🌿 Thủy sinh", paramValue: "Plant Growth"),
    AquaChipOption(id: "sunrise", label: "🌅 Bình minh", paramValue: "Sunrise/Sunset"),
    AquaChipOption(id: "moonlight", label: "🌙 Ánh trăng", paramValue: "Moonlight"),
    AquaChipOption(id: "feeding", label: "🐟 Cho ăn", paramValue: "Feeding"),
    AquaChipOption(id: "maintenance", label: "🔧 Vệ sinh", paramValue: "Maintenance"),
    AquaChipOption(id: "acclimation", label: "💧 Thích nghi", paramValue: "Acclimation")
]

private let aquariumColorEffects: [AquaChipOption] = [
    AquaChipOption(id: "static", label: "💡 Tĩnh", paramValue: "Static"),
    AquaChipOption(id: "shimmer", label: "💧 Sóng nước", paramValue: "Water Shimmer"),
    AquaChipOption(id: "cloud", label: "☁️ Mây trôi", paramValue: "Cloud Passing"),
    AquaChipOption(id: "sparkle", label: "✨ Lấp lánh", paramValue: "Starlight Sparkle")
]

private let aquariumNatureScenes: [AquaChipOption] = [
    AquaChipOption(id: "storm", label: "⛈️ Mưa giông", paramValue: "Thunderstorm"),
    AquaChipOption(id: "ocean", label: "🌊 Đại dương", paramValue: "Ocean Wave"),
    AquaChipOption(id: "sunset", label: "🌅 Hoàng hôn", paramValue: "Sunset Glow"),
    AquaChipOption(id: "rainbow", label: "🌈 Cầu vồng", paramValue: "Rainbow Flow")
]

// MARK: - ViewModel

final class SmartAquariumViewModel: ObservableObject, ParamUpdateProtocol {
    @Published var deviceName: String = "Đèn Hồ Cá Nexus"
    @Published var isOnline: Bool = true
    @Published var isLocalNetwork: Bool = false
    @Published var supportsEncryption: Bool = false
    @Published var fwVersion: String = "v1.0 (ESP32-C3 RainMaker)"

    @Published var isPowerOn: Bool = true
    @Published var hue: Double = 200
    @Published var saturation: Double = 100
    @Published var brightness: Double = 85

    @Published var selectedMode: String = "Daylight"
    @Published var selectedEffect: String = "Static"
    @Published var isAutoCycleOn: Bool = false
    @Published var lightingTodayText: String = "0h 00m / 8h"

    @Published var dailyTimerEnabled: Bool = false
    @Published var dailyTimerOnHour: Int = 7
    @Published var dailyTimerOnMin: Int = 0
    @Published var dailyTimerOffHour: Int = 21
    @Published var dailyTimerOffMin: Int = 0

    @Published var insightsRaw: String? = nil
    @Published var telemetryHistory: [Int] = [45, 50, 60, 60, 75, 70, 85]
    @Published var eventLogHistory: [String] = []

    @Published var isUpdating: Bool = false
    @Published var toastMessage: String? = nil

    // Drag-guards to prevent 5s polling from overwriting active user drags
    var isDraggingBrightness: Bool = false
    var isDraggingHue: Bool = false

    var device: Device
    private var skipNextPoll = false
    private var toastWorkItem: DispatchWorkItem?
    private var lastReportedOnlineState: Bool? = nil
    private var powerParamName = "Power"

    init(device: Device) {
        self.device = device
        NexusLocalNotifier.requestPermissionIfNeeded()
        syncFromDevice()
        if eventLogHistory.isEmpty {
            recordEvent("Đồng bộ Telemetry ESP32-C3 (\(isPowerOn ? "Đang bật \(Int(brightness))%" : "Chế độ chờ"))")
            recordEvent("Khởi tạo WS2812B (GPIO 4 & GPIO 8) & Power Manager")
        }
    }

    var currentHexColor: String {
        let uiColor = UIColor(hue: CGFloat(hue / 360.0), saturation: CGFloat(saturation / 100.0), brightness: 1.0, alpha: 1.0)
        var r: CGFloat = 0, g: CGFloat = 0, b: CGFloat = 0, a: CGFloat = 0
        uiColor.getRed(&r, green: &g, blue: &b, alpha: &a)
        return String(format: "#%02X%02X%02X", Int(round(r * 255)), Int(round(g * 255)), Int(round(b * 255)))
    }

    var currentPreviewColor: Color {
        Color(hue: hue / 360.0, saturation: saturation / 100.0, brightness: 1.0)
    }

    var powerSubtext: String {
        if isPowerOn {
            let curB = Int(brightness)
            let watts = max(0.5, (Double(curB) / 100.0) * 9.0)
            return String(format: "%.1fW • 5V WS2812B • Độ sáng: %d%%", watts, curB)
        } else {
            return "Chế độ chờ: 0.2W • Light Sleep"
        }
    }

    var dailyTimerSummaryText: String {
        let onStr = String(format: "%02d:%02d", dailyTimerOnHour, dailyTimerOnMin)
        let offStr = String(format: "%02d:%02d", dailyTimerOffHour, dailyTimerOffMin)
        if dailyTimerEnabled {
            return "Bật \(onStr) • Tắt \(offStr) (Lặp mỗi ngày)"
        } else {
            return "Đang tắt (\(onStr) – \(offStr)) • Chạm để cài giờ"
        }
    }

    func syncFromDevice() {
        deviceName = device.getDeviceName() ?? device.name ?? "Đèn Hồ Cá Nexus"
        let newOnline = device.node?.isConnected ?? false
        if let prevOnline = lastReportedOnlineState, prevOnline != newOnline {
            if !newOnline {
                NexusLocalNotifier.send(
                    id: "nexus_offline_\(device.node?.node_id ?? "node")",
                    title: "🔌 \(deviceName) bị mất kết nối",
                    body: "Thiết bị đang Ngoại tuyến. Vui lòng kiểm tra nguồn điện hoặc Wi-Fi."
                )
            } else {
                NexusLocalNotifier.send(
                    id: "nexus_online_\(device.node?.node_id ?? "node")",
                    title: "🟢 \(deviceName) đã kết nối lại",
                    body: "Đèn hồ cá đã trực tuyến trở lại và sẵn sàng điều khiển."
                )
            }
        }
        lastReportedOnlineState = newOnline
        isOnline = newOnline
        isLocalNetwork = device.node?.localNetwork ?? false
        supportsEncryption = device.node?.supportsEncryption ?? false
        if let fw = device.node?.info?.fw_version, !fw.isEmpty {
            fwVersion = fw
        }

        for p in device.params ?? [] {
            let name = (p.name ?? "").lowercased()
            let pType = (p.type ?? "").lowercased()

            if name == "aquarium mode" {
                if let str = p.value as? String { selectedMode = str }
            } else if name == "light effect" {
                if let str = p.value as? String { selectedEffect = str }
            } else if name == "daily timer" {
                if let str = p.value as? String { parseDailyTimer(str) }
            } else if name == "auto 24h cycle" {
                if let b = p.value as? Bool { isAutoCycleOn = b }
            } else if name == "lighting today" {
                if let str = p.value as? String {
                    lightingTodayText = str
                    checkAlgaePhotoperiodAlert(str)
                }
            } else if name == "esp insights" {
                if let str = p.value as? String { insightsRaw = str }
            } else if name == "power mode" {
                continue
            } else if name.contains("power") || pType.contains("power") {
                powerParamName = p.name ?? "Power"
                if let b = p.value as? Bool { isPowerOn = b }
            } else if name.contains("hue") || pType.contains("hue") {
                if !isDraggingHue, let val = numericValue(p.value) {
                    hue = min(360, max(0, val))
                }
            } else if name.contains("bright") || pType.contains("bright") {
                if !isDraggingBrightness, let val = numericValue(p.value) {
                    brightness = min(100, max(1, val))
                    pushTelemetrySample(isPowerOn ? Int(brightness) : 0)
                }
            } else if name.contains("saturat") || pType.contains("saturat") {
                if !isDraggingHue, let val = numericValue(p.value) {
                    saturation = min(100, max(0, val))
                }
            }
        }
    }

    private func checkAlgaePhotoperiodAlert(_ photoText: String) {
        guard let hRange = photoText.range(of: #"\d+(?=h)"#, options: .regularExpression),
              let hours = Int(photoText[hRange]), hours >= 8 else { return }
        let df = DateFormatter()
        df.dateFormat = "yyyy-MM-dd"
        let todayKey = df.string(from: Date())
        if NexusLocalNotifier.notifiedAlgaeDateKey != todayKey {
            NexusLocalNotifier.notifiedAlgaeDateKey = todayKey
            NexusLocalNotifier.send(
                id: "nexus_algae_\(todayKey)",
                title: "⚠️ Cảnh báo rêu hại • \(deviceName)",
                body: "Đèn đã chiếu sáng \(photoText) hôm nay. Nên tắt đèn hoặc chuyển sang Ánh trăng để hạn chế rêu hại."
            )
        }
    }

    private func numericValue(_ value: Any?) -> Double? {
        if let i = value as? Int { return Double(i) }
        if let f = value as? Float { return Double(f) }
        if let d = value as? Double { return d }
        if let n = value as? NSNumber { return n.doubleValue }
        return nil
    }

    private func parseDailyTimer(_ str: String) {
        let parts = str.split(separator: "|").map(String.init)
        guard parts.count == 3 else { return }
        dailyTimerEnabled = parts[0].uppercased() == "ON"
        let onParts = parts[1].split(separator: ":").compactMap { Int($0) }
        let offParts = parts[2].split(separator: ":").compactMap { Int($0) }
        if onParts.count == 2 {
            dailyTimerOnHour = onParts[0]
            dailyTimerOnMin = onParts[1]
        }
        if offParts.count == 2 {
            dailyTimerOffHour = offParts[0]
            dailyTimerOffMin = offParts[1]
        }
    }

    // MARK: - Device Parameter Updates

    func togglePower() {
        let newState = !isPowerOn
        isPowerOn = newState
        pushTelemetrySample(newState ? Int(brightness) : 0)
        sendParam(powerParamName, value: newState)
    }

    func setHueAndPureSaturation(_ newHue: Double) {
        let clampedHue = Int(round(newHue)).clamped(to: 0...360)
        hue = Double(clampedHue)
        saturation = 100
        selectedMode = "Custom"
        recordEvent("Đổi màu RGB → \(currentHexColor) (Hue \(clampedHue)°)")
        sendParams(["Hue": clampedHue, "Saturation": 100])
    }

    func setMoodPreset(hue: Int, saturation: Int, name: String) {
        self.hue = Double(hue)
        self.saturation = Double(saturation)
        self.selectedMode = "Custom"
        recordEvent("Chọn Preset: \(name) (\(currentHexColor))")
        showToast("Đã chọn: \(name)")
        sendParams(["Hue": hue, "Saturation": saturation])
    }

    func commitBrightness(_ value: Double) {
        let clamped = Int(round(value)).clamped(to: 1...100)
        brightness = Double(clamped)
        pushTelemetrySample(isPowerOn ? clamped : 0)
        sendParam("Brightness", value: clamped)
    }

    func selectAquariumMode(_ mode: String) {
        selectedMode = mode
        sendParam("Aquarium Mode", value: mode)
    }

    func selectLightEffect(_ effect: String) {
        selectedEffect = effect
        sendParam("Light Effect", value: effect)
    }

    func setAutoCycle(_ enabled: Bool) {
        isAutoCycleOn = enabled
        sendParam("Auto 24h Cycle", value: enabled)
        showToast(enabled ? "🌅 Đã bật Chu kỳ Mặt trời 24h tự động" : "Đã tắt Chu kỳ 24h tự động")
    }

    func saveDailyTimer(enabled: Bool, onHour: Int, onMin: Int, offHour: Int, offMin: Int) {
        dailyTimerEnabled = enabled
        dailyTimerOnHour = onHour
        dailyTimerOnMin = onMin
        dailyTimerOffHour = offHour
        dailyTimerOffMin = offMin
        let payload = String(format: "%@|%02d:%02d|%02d:%02d", enabled ? "ON" : "OFF", onHour, onMin, offHour, offMin)
        sendParam("Daily Timer", value: payload)
        if enabled {
            showToast(String(format: "⏰ Đã lưu lịch: Bật %02d:%02d • Tắt %02d:%02d", onHour, onMin, offHour, offMin))
        } else {
            showToast("Đã tắt hẹn giờ hàng ngày")
        }
    }

    func handleVoiceCommand(_ spokenText: String) {
        let lower = spokenText.lowercased()
        showToast("🎙️ \"\(spokenText)\"")

        if lower.contains("tắt") || lower.contains("off") {
            isPowerOn = false
            sendParam(powerParamName, value: false)
        } else if lower.contains("thủy sinh") || lower.contains("plant") {
            selectAquariumMode("Plant Growth")
        } else if lower.contains("bình minh") || lower.contains("hoàng hôn") || lower.contains("sunrise") {
            selectAquariumMode("Sunrise/Sunset")
        } else if lower.contains("ánh trăng") || lower.contains("trăng") || lower.contains("moon") {
            selectAquariumMode("Moonlight")
        } else if lower.contains("cho ăn") || lower.contains("feed") {
            selectAquariumMode("Feeding")
        } else if lower.contains("vệ sinh") || lower.contains("bảo dưỡng") {
            selectAquariumMode("Maintenance")
        } else if lower.contains("thích nghi") {
            selectAquariumMode("Acclimation")
        } else if lower.contains("cầu vồng") || lower.contains("rainbow") {
            selectLightEffect("Rainbow Flow")
        } else if lower.contains("đại dương") || lower.contains("ocean wave") {
            selectLightEffect("Ocean Wave")
        } else if lower.contains("hiệu ứng hoàng hôn") || lower.contains("sunset glow") {
            selectLightEffect("Sunset Glow")
        } else if lower.contains("lấp lánh") || lower.contains("ánh sao") || lower.contains("sparkle") || lower.contains("starlight") {
            selectLightEffect("Starlight Sparkle")
        } else if lower.contains("sóng nước") || lower.contains("sóng") || lower.contains("shimmer") {
            selectLightEffect("Water Shimmer")
        } else if lower.contains("mây trôi") || lower.contains("mây") || lower.contains("cloud") {
            selectLightEffect("Cloud Passing")
        } else if lower.contains("mưa") || lower.contains("giông") || lower.contains("sấm") || lower.contains("storm") {
            selectLightEffect("Thunderstorm")
        } else if lower.contains("tĩnh") || lower.contains("static") {
            selectLightEffect("Static")
        } else if lower.contains("24") || lower.contains("chu kỳ") {
            let turnOn = !lower.contains("tắt")
            setAutoCycle(turnOn)
        } else if lower.contains("đọc sách") || lower.contains("ấm") || lower.contains("vàng") || lower.contains("warm") {
            setMoodPreset(hue: 40, saturation: 80, name: "Warm White")
        } else if lower.contains("xanh") || lower.contains("ocean") || lower.contains("blue") {
            setMoodPreset(hue: 195, saturation: 100, name: "Ocean Blue")
        } else if lower.contains("cam") || lower.contains("đỏ") || lower.contains("sunset") || lower.contains("red") {
            setMoodPreset(hue: 18, saturation: 90, name: "Sunset")
        } else if lower.contains("tím") || lower.contains("hồng") || lower.contains("party") {
            setMoodPreset(hue: 295, saturation: 100, name: "Neon Party")
        } else if lower.contains("trắng") || lower.contains("daylight") {
            selectAquariumMode("Daylight")
        } else if lower.contains("sáng") || lower.contains("%") || lower.contains("phần trăm") {
            let digits = lower.filter { $0.isNumber }
            var level = 80
            if let parsed = Int(digits) {
                level = parsed.clamped(to: 1...100)
            } else if lower.contains("tối đa") || lower.contains("hết cỡ") {
                level = 100
            } else if lower.contains("nhỏ") || lower.contains("yếu") {
                level = 25
            }
            commitBrightness(Double(level))
        } else {
            isPowerOn = true
            sendParam(powerParamName, value: true)
        }
    }

    private func sendParam(_ key: String, value: Any) {
        recordEvent("\(key) → \(value)")
        sendParams([key: value])
    }

    private func sendParams(_ paramsDict: [String: Any]) {
        guard let nodeId = device.node?.node_id, let devName = device.name else { return }
        skipNextPoll = true
        isUpdating = true
        DeviceControlHelper.updateParam(nodeID: nodeId, parameter: [devName: paramsDict], delegate: self) { [weak self] _ in
            DispatchQueue.main.async {
                self?.isUpdating = false
                self?.refreshParams(force: true)
            }
        }
    }

    func failureInUpdatingParam() {
        DispatchQueue.main.async {
            self.isUpdating = false
            self.showToast("Cập nhật thông số thất bại")
        }
    }

    func refreshNodeInfo(completion: (() -> Void)? = nil) {
        guard let nodeId = device.node?.node_id else {
            completion?()
            return
        }
        NetworkManager.shared.getNodeInfo(nodeId: nodeId) { [weak self] node, error in
            DispatchQueue.main.async {
                defer { completion?() }
                guard let self = self, error == nil, let updatedNode = node else { return }
                if let index = User.shared.associatedNodeList?.firstIndex(where: { $0.node_id == nodeId }) {
                    let oldNode = User.shared.associatedNodeList![index]
                    updatedNode.localNetwork = oldNode.localNetwork
                    User.shared.associatedNodeList![index] = updatedNode
                }
                if let currentDevice = updatedNode.devices?.first(where: { $0.name == self.device.name }) {
                    self.device = currentDevice
                }
                self.syncFromDevice()
            }
        }
    }

    func refreshParams(force: Bool = false) {
        if isDraggingBrightness || isDraggingHue { return }
        if !force && skipNextPoll {
            skipNextPoll = false
            return
        }
        guard device.isReachable() else { return }
        NetworkManager.shared.getDeviceParam(device: device) { [weak self] error in
            guard error == nil else { return }
            DispatchQueue.main.async {
                self?.syncFromDevice()
            }
        }
    }

    private func pushTelemetrySample(_ value: Int) {
        let clamped = value.clamped(to: 0...100)
        telemetryHistory.append(clamped)
        while telemetryHistory.count > 12 {
            telemetryHistory.removeFirst()
        }
    }

    private func recordEvent(_ desc: String) {
        let formatter = DateFormatter()
        formatter.dateFormat = "HH:mm:ss"
        let ts = formatter.string(from: Date())
        eventLogHistory.insert("[\(ts)] \(desc)", at: 0)
        while eventLogHistory.count > 6 {
            eventLogHistory.removeLast()
        }
    }

    func showToast(_ message: String) {
        toastWorkItem?.cancel()
        withAnimation(.easeInOut(duration: 0.2)) {
            toastMessage = message
        }
        let work = DispatchWorkItem { [weak self] in
            withAnimation(.easeInOut(duration: 0.2)) {
                self?.toastMessage = nil
            }
        }
        toastWorkItem = work
        DispatchQueue.main.asyncAfter(deadline: .now() + 2.4, execute: work)
    }
}

private extension Int {
    func clamped(to range: ClosedRange<Int>) -> Int {
        return Swift.min(Swift.max(self, range.lowerBound), range.upperBound)
    }
}

// MARK: - Main SwiftUI Screen (Dark Midnight Abyss Theme)

struct SmartAquariumControlView: View {
    @ObservedObject var vm: SmartAquariumViewModel
    let onBack: () -> Void
    let onOpenNodeDetails: () -> Void

    @State private var selectedTab: Int = 0
    @State private var showDailyTimerSheet = false
    @State private var showInsightsSheet = false
    @State private var showVoiceSheet = false
    @State private var showOtaAlert = false
    @State private var haloPulse = false
    @State private var powerScale: CGFloat = 1.0

    var body: some View {
        ZStack(alignment: .bottom) {
            NexusColors.background.ignoresSafeArea()

            VStack(spacing: 0) {
                topHeaderBar
                ScrollView(showsIndicators: false) {
                    VStack(spacing: 10) {
                        heroPowerCard
                        deviceControlTabBar

                        if selectedTab == 0 {
                            colorWheelCard
                            brightnessCard
                        } else if selectedTab == 1 {
                            aquariumModesCard
                        } else {
                            aquariumScheduleCard
                            ecoPowerCard
                        }
                    }
                    .padding(.horizontal, 14)
                    .padding(.top, 10)
                    .padding(.bottom, 16)
                }
                .refreshable {
                    await withCheckedContinuation { cont in
                        vm.refreshNodeInfo { cont.resume() }
                    }
                }

                floatingBottomDock
            }

            if let toast = vm.toastMessage {
                Text(toast)
                    .font(.system(size: 12, weight: .semibold))
                    .foregroundColor(NexusColors.textPrimary)
                    .padding(.horizontal, 16)
                    .padding(.vertical, 10)
                    .background(NexusColors.chipActiveBg)
                    .overlay(Capsule().stroke(NexusColors.primary.opacity(0.6), lineWidth: 1))
                    .clipShape(Capsule())
                    .shadow(color: Color.black.opacity(0.25), radius: 10, y: 4)
                    .padding(.bottom, 96)
                    .transition(.move(edge: .bottom).combined(with: .opacity))
            }
        }
        .onAppear {
            updateHaloAnimation()
        }
        .onChange(of: vm.isPowerOn) { _ in
            updateHaloAnimation()
        }
        .sheet(isPresented: $showDailyTimerSheet) {
            DailyTimerSheetView(vm: vm)
        }
        .sheet(isPresented: $showInsightsSheet) {
            InsightsDashboardSheetView(vm: vm)
        }
        .sheet(isPresented: $showVoiceSheet) {
            VoiceControlSheetView(vm: vm)
        }
        .sheet(isPresented: $showOtaAlert) {
            LiveOtaUpdateSheetView(vm: vm, onOpenNodeDetails: onOpenNodeDetails)
        }
    }

    private var deviceControlTabBar: some View {
        let tabs: [(Int, String)] = [
            (0, "🎨 Màu & Sáng"),
            (1, "🐠 Hồ cá"),
            (2, "⏰ Lịch & Eco")
        ]
        return HStack(spacing: 6) {
            ForEach(tabs, id: \.0) { idx, title in
                let active = selectedTab == idx
                Button(action: {
                    UIImpactFeedbackGenerator(style: .light).impactOccurred()
                    withAnimation(.easeInOut(duration: 0.18)) {
                        selectedTab = idx
                    }
                }) {
                    Text(title)
                        .font(.system(size: 12, weight: .bold))
                        .foregroundColor(active ? NexusColors.primary : NexusColors.textSecondary)
                        .frame(maxWidth: .infinity)
                        .padding(.vertical, 9)
                        .background(active ? NexusColors.chipActiveBg : NexusColors.chipInactiveBg)
                        .clipShape(Capsule())
                        .overlay(
                            Capsule().stroke(active ? NexusColors.primary : NexusColors.chipInactiveBorder, lineWidth: active ? 1.2 : 1)
                        )
                }
                .buttonStyle(.plain)
            }
        }
    }

    private func updateHaloAnimation() {
        if vm.isPowerOn {
            withAnimation(.easeInOut(duration: 1.8).repeatForever(autoreverses: true)) {
                haloPulse = true
            }
        } else {
            withAnimation(.easeOut(duration: 0.25)) {
                haloPulse = false
            }
        }
    }

    // MARK: - Top Header Bar

    private var topHeaderBar: some View {
        VStack(spacing: 0) {
            HStack {
                Button(action: onBack) {
                    Image(systemName: "chevron.left")
                        .font(.system(size: 16, weight: .semibold))
                        .foregroundColor(NexusColors.textPrimary)
                        .frame(width: 36, height: 36)
                        .background(NexusColors.cardBackground)
                        .cornerRadius(12)
                        .overlay(RoundedRectangle(cornerRadius: 12).stroke(NexusColors.cardBorder, lineWidth: 1))
                }

                Spacer()

                VStack(spacing: 2) {
                    HStack(spacing: 5) {
                        Text(vm.deviceName)
                            .font(.system(size: 15, weight: .bold))
                            .foregroundColor(NexusColors.textPrimary)
                            .lineLimit(1)
                        if vm.isOnline || vm.isLocalNetwork {
                            Image(systemName: "lock.fill")
                                .font(.system(size: 11))
                                .foregroundColor(NexusColors.primary)
                        }
                    }

                    HStack(spacing: 5) {
                        Circle()
                            .fill(vm.isOnline || vm.isLocalNetwork ? NexusColors.emerald : NexusColors.alertRed)
                            .frame(width: 6, height: 6)
                        Text(statusBadgeText)
                            .font(.system(size: 10, weight: .bold, design: .monospaced))
                            .foregroundColor(vm.isOnline || vm.isLocalNetwork ? NexusColors.emerald : NexusColors.alertRed)
                    }
                }

                Spacer()

                Button(action: onOpenNodeDetails) {
                    Image(systemName: "info.circle")
                        .font(.system(size: 17, weight: .semibold))
                        .foregroundColor(NexusColors.textPrimary)
                        .frame(width: 36, height: 36)
                        .background(NexusColors.cardBackground)
                        .cornerRadius(12)
                        .overlay(RoundedRectangle(cornerRadius: 12).stroke(NexusColors.cardBorder, lineWidth: 1))
                }
            }
            .padding(.horizontal, 14)
            .frame(height: 56)
            .background(NexusColors.background)

            Rectangle().fill(NexusColors.cardBorder.opacity(0.6)).frame(height: 1)
        }
    }

    private var statusBadgeText: String {
        if vm.isLocalNetwork { return "TRỰC TUYẾN • LAN" }
        if vm.isOnline { return "TRỰC TUYẾN • CLOUD" }
        return "NGOẠI TUYẾN"
    }

    // MARK: - Card 1: Hero Power & Voice Card (Dark Abyss Gradient + Pulsing Halo)

    private var heroPowerCard: some View {
        ZStack(alignment: .topTrailing) {
            VStack(spacing: 4) {
                ZStack {
                    if vm.isPowerOn {
                        Circle()
                            .fill(
                                RadialGradient(
                                    gradient: Gradient(colors: [
                                        NexusColors.accentCyan.opacity(haloPulse ? 0.45 : 0.22),
                                        NexusColors.accentCyan.opacity(0.0)
                                    ]),
                                    center: .center,
                                    startRadius: 24,
                                    endRadius: 58
                                )
                            )
                            .frame(width: 116, height: 116)
                            .scaleEffect(haloPulse ? 1.12 : 0.94)
                    }

                    Button(action: {
                        UIImpactFeedbackGenerator(style: .medium).impactOccurred()
                        withAnimation(.spring(response: 0.2, dampingFraction: 0.45)) {
                            powerScale = 0.9
                        }
                        DispatchQueue.main.asyncAfter(deadline: .now() + 0.12) {
                            withAnimation(.spring(response: 0.3, dampingFraction: 0.5)) {
                                powerScale = 1.0
                            }
                        }
                        vm.togglePower()
                    }) {
                        ZStack {
                            Circle()
                                .fill(
                                    LinearGradient(
                                        gradient: Gradient(colors: vm.isPowerOn
                                                           ? [NexusColors.powerOnStart, NexusColors.powerOnMid, NexusColors.powerOnEnd]
                                                           : [NexusColors.powerOffStart, NexusColors.powerOffEnd]),
                                        startPoint: .topLeading,
                                        endPoint: .bottomTrailing
                                    )
                                )
                                .frame(width: 84, height: 84)
                                .overlay(
                                    Circle()
                                        .stroke(vm.isPowerOn ? Color.white.opacity(0.5) : NexusColors.cardBorder, lineWidth: 2)
                                )
                                .shadow(color: (vm.isPowerOn ? NexusColors.accentCyan : Color.black).opacity(0.45), radius: 14, y: 4)

                            Image(systemName: "power")
                                .font(.system(size: 32, weight: .bold))
                                .foregroundColor(vm.isPowerOn ? Color(hex: 0x041B24) : NexusColors.textMuted)
                        }
                    }
                    .scaleEffect(powerScale)
                    .buttonStyle(.plain)
                }

                Text(vm.isPowerOn ? "ĐANG BẬT" : "ĐÃ TẮT")
                    .font(.system(size: 12, weight: .bold, design: .monospaced))
                    .foregroundColor(vm.isPowerOn ? NexusColors.accentCyan : NexusColors.textMuted)
                    .padding(.top, 2)

                Text(vm.powerSubtext)
                    .font(.system(size: 11, design: .monospaced))
                    .foregroundColor(NexusColors.textMuted)
            }
            .frame(maxWidth: .infinity)
            .padding(14)

            Button(action: { showVoiceSheet = true }) {
                Image(systemName: "mic.fill")
                    .font(.system(size: 15, weight: .semibold))
                    .foregroundColor(NexusColors.accentCyan)
                    .frame(width: 36, height: 36)
                    .background(NexusColors.voiceCircleBg)
                    .clipShape(Circle())
                    .overlay(Circle().stroke(NexusColors.primary, lineWidth: 1.2))
            }
            .padding(14)
        }
        .background(
            LinearGradient(
                gradient: Gradient(colors: [NexusColors.heroGradStart, NexusColors.heroGradMid, NexusColors.heroGradEnd]),
                startPoint: .top,
                endPoint: .bottom
            )
        )
        .cornerRadius(20)
        .overlay(RoundedRectangle(cornerRadius: 20).stroke(NexusColors.cardBorder, lineWidth: 1))
    }

    // MARK: - Card 2: Interactive RGB Color Wheel

    private var colorWheelCard: some View {
        VStack(spacing: 8) {
            HStack {
                HStack(spacing: 6) {
                    Image(systemName: "paintpalette.fill")
                        .font(.system(size: 14))
                        .foregroundColor(NexusColors.primary)
                    Text("Vòng màu RGB")
                        .font(.system(size: 12, weight: .bold))
                        .foregroundColor(NexusColors.textPrimary)
                }
                Spacer()
                Text(vm.currentHexColor)
                    .font(.system(size: 11, weight: .bold, design: .monospaced))
                    .foregroundColor(NexusColors.accentCyan)
                    .padding(.horizontal, 10)
                    .padding(.vertical, 4)
                    .background(NexusColors.voiceCircleBg)
                    .overlay(Capsule().stroke(NexusColors.primary.opacity(0.8), lineWidth: 1))
                    .clipShape(Capsule())
            }

            RGBHueRingView(
                hue: $vm.hue,
                previewColor: vm.currentPreviewColor,
                onDragStateChanged: { dragging in
                    vm.isDraggingHue = dragging
                },
                onCommit: { committedHue in
                    vm.isDraggingHue = false
                    vm.setHueAndPureSaturation(committedHue)
                }
            )
            .frame(width: 196, height: 196)
            .padding(.vertical, 4)
        }
        .padding(14)
        .nexusDarkCardStyle()
    }

    // MARK: - Card 3: Brightness Slider (with Drag-Guard)

    private var brightnessCard: some View {
        VStack(spacing: 8) {
            HStack {
                HStack(spacing: 6) {
                    Image(systemName: "sun.max.fill")
                        .font(.system(size: 14))
                        .foregroundColor(NexusColors.primary)
                    Text("Độ sáng đèn")
                        .font(.system(size: 12, weight: .bold))
                        .foregroundColor(NexusColors.textPrimary)
                }
                Spacer()
                Text("\(Int(vm.brightness))%")
                    .font(.system(size: 12, weight: .bold, design: .monospaced))
                    .foregroundColor(NexusColors.accentCyan)
            }

            HStack(spacing: 8) {
                Image(systemName: "sun.min")
                    .font(.system(size: 14))
                    .foregroundColor(NexusColors.textLight)

                Slider(
                    value: $vm.brightness,
                    in: 1...100,
                    step: 1,
                    onEditingChanged: { editing in
                        vm.isDraggingBrightness = editing
                        if !editing {
                            vm.commitBrightness(vm.brightness)
                        }
                    }
                )
                .tint(NexusColors.primary)

                Image(systemName: "sun.max.fill")
                    .font(.system(size: 15))
                    .foregroundColor(NexusColors.accentCyan)
            }
        }
        .padding(14)
        .nexusDarkCardStyle()
    }

    // MARK: - Tab 2 Card: Smart Aquarium Spectrum Modes & WS2812B Effects (clean, separated from Schedule)

    private var aquariumModesCard: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text("Chế độ Đèn Hồ Cá")
                .font(.system(size: 12, weight: .bold))
                .foregroundColor(NexusColors.textPrimary)

            // 7 Spectrum Mode Chips
            ScrollView(.horizontal, showsIndicators: false) {
                HStack(spacing: 6) {
                    ForEach(aquariumModes) { mode in
                        let isSelected = vm.selectedMode.caseInsensitiveCompare(mode.paramValue) == .orderedSame
                        Button(action: {
                            UIImpactFeedbackGenerator(style: .light).impactOccurred()
                            vm.selectAquariumMode(mode.paramValue)
                        }) {
                            Text(mode.label)
                                .font(.system(size: 11, weight: .bold))
                                .foregroundColor(isSelected ? NexusColors.accentCyan : NexusColors.textSecondary)
                                .padding(.horizontal, 12)
                                .padding(.vertical, 7)
                                .background(isSelected ? NexusColors.chipActiveBg : NexusColors.chipInactiveBg)
                                .clipShape(Capsule())
                                .overlay(
                                    Capsule()
                                        .stroke(isSelected ? NexusColors.primary : NexusColors.chipInactiveBorder, lineWidth: isSelected ? 1.2 : 1)
                                )
                        }
                        .buttonStyle(.plain)
                    }
                }
            }

            Rectangle().fill(NexusColors.divider).frame(height: 1)

            // Row 1: Modulation effects (follow current Mode color)
            Text("Hiệu ứng theo màu đèn")
                .font(.system(size: 12, weight: .bold))
                .foregroundColor(NexusColors.textPrimary)

            ScrollView(.horizontal, showsIndicators: false) {
                HStack(spacing: 6) {
                    ForEach(aquariumColorEffects) { effect in
                        let isSelected = vm.selectedEffect.caseInsensitiveCompare(effect.paramValue) == .orderedSame
                        Button(action: {
                            UIImpactFeedbackGenerator(style: .light).impactOccurred()
                            vm.selectLightEffect(effect.paramValue)
                        }) {
                            Text(effect.label)
                                .font(.system(size: 11, weight: .bold))
                                .foregroundColor(isSelected ? NexusColors.accentCyan : NexusColors.textSecondary)
                                .padding(.horizontal, 11)
                                .padding(.vertical, 7)
                                .background(isSelected ? NexusColors.chipActiveBg : NexusColors.chipInactiveBg)
                                .clipShape(Capsule())
                                .overlay(
                                    Capsule()
                                        .stroke(isSelected ? NexusColors.primary : NexusColors.chipInactiveBorder, lineWidth: isSelected ? 1.2 : 1)
                                )
                        }
                        .buttonStyle(.plain)
                    }
                }
            }

            // Row 2: Nature scenes (dedicated color palette, follows Brightness)
            Text("Cảnh sắc thiên nhiên")
                .font(.system(size: 12, weight: .bold))
                .foregroundColor(NexusColors.textPrimary)
                .padding(.top, 2)

            ScrollView(.horizontal, showsIndicators: false) {
                HStack(spacing: 6) {
                    ForEach(aquariumNatureScenes) { effect in
                        let isSelected = vm.selectedEffect.caseInsensitiveCompare(effect.paramValue) == .orderedSame
                        Button(action: {
                            UIImpactFeedbackGenerator(style: .light).impactOccurred()
                            vm.selectLightEffect(effect.paramValue)
                        }) {
                            Text(effect.label)
                                .font(.system(size: 11, weight: .bold))
                                .foregroundColor(isSelected ? NexusColors.accentCyan : NexusColors.textSecondary)
                                .padding(.horizontal, 11)
                                .padding(.vertical, 7)
                                .background(isSelected ? NexusColors.chipActiveBg : NexusColors.chipInactiveBg)
                                .clipShape(Capsule())
                                .overlay(
                                    Capsule()
                                        .stroke(isSelected ? NexusColors.primary : NexusColors.chipInactiveBorder, lineWidth: isSelected ? 1.2 : 1)
                                )
                        }
                        .buttonStyle(.plain)
                    }
                }
            }
        }
        .padding(14)
        .nexusDarkCardStyle()
    }

    // MARK: - Tab 3 Card: Photoperiod Today, Auto 24h Cycle & Daily Timer

    private var aquariumScheduleCard: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack {
                Text("Lịch chiếu sáng & Chu kỳ 24h")
                    .font(.system(size: 12, weight: .bold))
                    .foregroundColor(NexusColors.textPrimary)
                Spacer()
                Text("☀️ \(vm.lightingTodayText)")
                    .font(.system(size: 10, weight: .bold, design: .monospaced))
                    .foregroundColor(NexusColors.accentCyan)
                    .padding(.horizontal, 9)
                    .padding(.vertical, 4)
                    .background(NexusColors.voiceCircleBg)
                    .overlay(Capsule().stroke(NexusColors.primary.opacity(0.7), lineWidth: 1))
                    .clipShape(Capsule())
            }

            Rectangle().fill(NexusColors.divider).frame(height: 1)

            // Auto 24h Circadian Cycle Switch
            HStack(spacing: 8) {
                VStack(alignment: .leading, spacing: 2) {
                    Text("Chu kỳ Mặt trời 24h tự động")
                        .font(.system(size: 12, weight: .bold))
                        .foregroundColor(NexusColors.textPrimary)
                    Text("06h Bình minh • 08h Thủy sinh • 19h Trăng • 22h Ngủ")
                        .font(.system(size: 10))
                        .foregroundColor(NexusColors.textMuted)
                }
                Spacer()
                Toggle("", isOn: Binding(
                    get: { vm.isAutoCycleOn },
                    set: { newVal in vm.setAutoCycle(newVal) }
                ))
                .labelsHidden()
                .tint(NexusColors.primary)
            }

            Rectangle().fill(NexusColors.divider).frame(height: 1)

            // Per-Device Daily ON/OFF Schedule Timer Row
            Button(action: { showDailyTimerSheet = true }) {
                HStack(spacing: 8) {
                    VStack(alignment: .leading, spacing: 2) {
                        Text("⏰ Hẹn giờ Bật / Tắt hàng ngày")
                            .font(.system(size: 12, weight: .bold))
                            .foregroundColor(NexusColors.textPrimary)
                        Text(vm.dailyTimerSummaryText)
                            .font(.system(size: 10))
                            .foregroundColor(vm.dailyTimerEnabled ? NexusColors.emerald : NexusColors.textMuted)
                    }
                    Spacer()
                    Text(vm.dailyTimerEnabled ? "ĐANG BẬT" : "CÀI GIỜ")
                        .font(.system(size: 10, weight: .bold, design: .monospaced))
                        .foregroundColor(vm.dailyTimerEnabled ? NexusColors.emerald : NexusColors.accentCyan)
                        .padding(.horizontal, 10)
                        .padding(.vertical, 5)
                        .background(vm.dailyTimerEnabled ? NexusColors.emeraldBg : NexusColors.chipInactiveBg)
                        .overlay(
                            Capsule().stroke(vm.dailyTimerEnabled ? NexusColors.emerald.opacity(0.6) : NexusColors.chipInactiveBorder, lineWidth: 1)
                        )
                        .clipShape(Capsule())
                }
            }
            .buttonStyle(.plain)
        }
        .padding(14)
        .nexusDarkCardStyle()
    }

    // MARK: - Card 5: Auto Power Management Status

    private var ecoPowerCard: some View {
        HStack(spacing: 10) {
            Image(systemName: "leaf.fill")
                .font(.system(size: 16))
                .foregroundColor(NexusColors.emerald)
                .frame(width: 34, height: 34)
                .background(NexusColors.emeraldBg)
                .cornerRadius(10)

            VStack(alignment: .leading, spacing: 2) {
                Text("Tiết kiệm năng lượng tự động")
                    .font(.system(size: 12, weight: .bold))
                    .foregroundColor(NexusColors.textPrimary)
                Text(vm.isPowerOn ? "Hiệu năng cao • 80MHz (Đèn bật)" : "Đang tiết kiệm điện • Light Sleep")
                    .font(.system(size: 11, weight: .bold, design: .monospaced))
                    .foregroundColor(vm.isPowerOn ? NexusColors.textMuted : NexusColors.emerald)
            }

            Spacer()

            Text(vm.isPowerOn ? "80 MHz" : "ECO ON")
                .font(.system(size: 10, weight: .bold, design: .monospaced))
                .foregroundColor(vm.isPowerOn ? NexusColors.textSecondary : NexusColors.emerald)
                .padding(.horizontal, 10)
                .padding(.vertical, 5)
                .background(vm.isPowerOn ? NexusColors.chipInactiveBg : NexusColors.emeraldBg)
                .overlay(
                    Capsule().stroke(vm.isPowerOn ? NexusColors.chipInactiveBorder : NexusColors.emerald.opacity(0.6), lineWidth: 1)
                )
                .clipShape(Capsule())
        }
        .padding(14)
        .nexusDarkCardStyle()
    }

    // MARK: - Fixed Floating Dark Bottom Dock (Crisp High-Contrast Icons)

    private var floatingBottomDock: some View {
        HStack(spacing: 0) {
            dockButton(icon: "mic.fill", title: "Giọng nói", highlight: true) {
                showVoiceSheet = true
            }
            dockButton(icon: "waveform.path.ecg", title: "ESP Insights", highlight: false) {
                showInsightsSheet = true
            }
            dockButton(icon: "arrow.down.circle.fill", title: "OTA", highlight: false) {
                showOtaAlert = true
            }
            dockButton(icon: "slider.horizontal.3", title: "Chi tiết", highlight: false) {
                onOpenNodeDetails()
            }
        }
        .padding(.vertical, 10)
        .background(NexusColors.dockBg)
        .cornerRadius(24)
        .overlay(RoundedRectangle(cornerRadius: 24).stroke(NexusColors.dockBorder, lineWidth: 1))
        .shadow(color: Color.black.opacity(0.45), radius: 12, y: 4)
        .padding(.horizontal, 14)
        .padding(.top, 6)
        .padding(.bottom, 10)
        .background(NexusColors.background)
    }

    private func dockButton(icon: String, title: String, highlight: Bool, action: @escaping () -> Void) -> some View {
        Button(action: action) {
            VStack(spacing: 4) {
                Image(systemName: icon)
                    .font(.system(size: 18, weight: .semibold))
                    .foregroundColor(highlight ? NexusColors.accentCyan : NexusColors.textPrimary)
                    .frame(width: 44, height: 44)
                    .background(highlight ? NexusColors.voiceCircleBg : NexusColors.chipInactiveBg)
                    .clipShape(Circle())
                    .overlay(
                        Circle().stroke(highlight ? NexusColors.primary : NexusColors.chipInactiveBorder, lineWidth: 1)
                    )
                Text(title)
                    .font(.system(size: 10, weight: .bold))
                    .foregroundColor(highlight ? NexusColors.accentCyan : NexusColors.textSecondary)
            }
            .frame(maxWidth: .infinity)
        }
        .buttonStyle(.plain)
    }
}

private extension View {
    func nexusDarkCardStyle() -> some View {
        self
            .background(NexusColors.cardBackground)
            .cornerRadius(16)
            .overlay(RoundedRectangle(cornerRadius: 16).stroke(NexusColors.cardBorder, lineWidth: 1))
    }
}

// MARK: - Interactive RGB Hue Ring Control

private struct RGBHueRingView: View {
    @Binding var hue: Double
    let previewColor: Color
    let onDragStateChanged: (Bool) -> Void
    let onCommit: (Double) -> Void

    private let ringLineWidth: CGFloat = 24

    var body: some View {
        GeometryReader { geo in
            let size = min(geo.size.width, geo.size.height)
            let radius = (size - ringLineWidth) / 2
            let center = CGPoint(x: geo.size.width / 2, y: geo.size.height / 2)
            let angleRad = (hue - 90) * .pi / 180
            let thumbX = center.x + radius * CGFloat(cos(angleRad))
            let thumbY = center.y + radius * CGFloat(sin(angleRad))

            ZStack {
                Circle()
                    .strokeBorder(
                        AngularGradient(
                            gradient: Gradient(colors: [
                                Color(hue: 0.0, saturation: 1, brightness: 1),
                                Color(hue: 0.166, saturation: 1, brightness: 1),
                                Color(hue: 0.333, saturation: 1, brightness: 1),
                                Color(hue: 0.5, saturation: 1, brightness: 1),
                                Color(hue: 0.666, saturation: 1, brightness: 1),
                                Color(hue: 0.833, saturation: 1, brightness: 1),
                                Color(hue: 1.0, saturation: 1, brightness: 1)
                            ]),
                            center: .center,
                            startAngle: .degrees(-90),
                            endAngle: .degrees(270)
                        ),
                        lineWidth: ringLineWidth
                    )

                // Center Swatch Preview
                VStack(spacing: 4) {
                    Circle()
                        .fill(previewColor)
                        .frame(width: 36, height: 36)
                        .overlay(Circle().stroke(Color.white.opacity(0.85), lineWidth: 2))
                        .shadow(color: previewColor.opacity(0.65), radius: 8, y: 2)
                    Text("LIVE PREVIEW")
                        .font(.system(size: 8, weight: .bold, design: .monospaced))
                        .foregroundColor(NexusColors.textSecondary)
                }
                .frame(width: 86, height: 86)
                .background(NexusColors.chipInactiveBg)
                .overlay(Circle().stroke(NexusColors.cardBorder, lineWidth: 1))
                .clipShape(Circle())

                // Draggable Thumb
                Circle()
                    .fill(Color.white)
                    .frame(width: 28, height: 28)
                    .overlay(Circle().fill(previewColor).frame(width: 20, height: 20))
                    .shadow(color: Color.black.opacity(0.45), radius: 5, y: 2)
                    .position(x: thumbX, y: thumbY)
            }
            .contentShape(Circle())
            .gesture(
                DragGesture(minimumDistance: 0)
                    .onChanged { value in
                        onDragStateChanged(true)
                        let dx = value.location.x - center.x
                        let dy = value.location.y - center.y
                        var deg = atan2(dy, dx) * 180 / .pi + 90
                        if deg < 0 { deg += 360 }
                        hue = deg.truncatingRemainder(dividingBy: 360)
                    }
                    .onEnded { _ in
                        onCommit(hue)
                    }
            )
        }
    }
}

// MARK: - Daily Timer Modal Sheet

private struct DailyTimerSheetView: View {
    @ObservedObject var vm: SmartAquariumViewModel
    @Environment(\.dismiss) private var dismiss

    @State private var enabled: Bool
    @State private var onDate: Date
    @State private var offDate: Date

    init(vm: SmartAquariumViewModel) {
        self.vm = vm
        _enabled = State(initialValue: vm.dailyTimerEnabled)
        let cal = Calendar.current
        _onDate = State(initialValue: cal.date(bySettingHour: vm.dailyTimerOnHour, minute: vm.dailyTimerOnMin, second: 0, of: Date()) ?? Date())
        _offDate = State(initialValue: cal.date(bySettingHour: vm.dailyTimerOffHour, minute: vm.dailyTimerOffMin, second: 0, of: Date()) ?? Date())
    }

    var body: some View {
        NavigationView {
            Form {
                Section {
                    Toggle("Bật hẹn giờ hàng ngày", isOn: $enabled)
                        .tint(NexusColors.primary)
                }

                Section(header: Text("Khung giờ bật / tắt")) {
                    DatePicker("☀️ Giờ tự động BẬT", selection: $onDate, displayedComponents: .hourAndMinute)
                        .onChange(of: onDate) { _ in enabled = true }
                    DatePicker("🌙 Giờ tự động TẮT", selection: $offDate, displayedComponents: .hourAndMinute)
                        .onChange(of: offDate) { _ in enabled = true }
                }

                Section {
                    Text("Lịch chạy trực tiếp trên ESP32-C3 (múi giờ VN). Đèn tự bật/tắt đúng giờ ngay cả khi tắt điện thoại.")
                        .font(.footnote)
                        .foregroundColor(NexusColors.textMuted)
                }
            }
            .navigationTitle("⏰ Hẹn giờ • \(vm.deviceName)")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .cancellationAction) {
                    Button("Hủy") { dismiss() }
                }
                ToolbarItem(placement: .confirmationAction) {
                    Button("Lưu") {
                        let cal = Calendar.current
                        let onH = cal.component(.hour, from: onDate)
                        let onM = cal.component(.minute, from: onDate)
                        let offH = cal.component(.hour, from: offDate)
                        let offM = cal.component(.minute, from: offDate)
                        vm.saveDailyTimer(enabled: enabled, onHour: onH, onMin: onM, offHour: offH, offMin: offM)
                        dismiss()
                    }
                    .font(.body.bold())
                }
            }
        }
    }
}

// MARK: - ESP Insights Telemetry Dashboard Sheet (Compact 2x2 Grid synced with Android)

private struct InsightsDashboardSheetView: View {
    @ObservedObject var vm: SmartAquariumViewModel
    @Environment(\.dismiss) private var dismiss

    private var parsedMetrics: (pmLabel: String, pmSub: String, pmColor: Color, heapText: String, heapStatus: String, heapColor: Color, rssiVal: String, rssiQual: String, wifiColor: Color, bannerText: String, bannerColor: Color) {
        let isEco = !vm.isPowerOn
        var cpuVal = isEco ? "10 MHz" : "80 MHz"
        var heapVal = "92 KB"
        var heapKb = 92
        var rssiVal = "-65 dBm"
        var rssiNum = -65

        if let raw = vm.insightsRaw, raw.contains("|") {
            let parts = raw.split(separator: "|").map { String($0).trimmingCharacters(in: .whitespaces) }
            if parts.count >= 3 {
                cpuVal = parts[0]
                heapVal = parts[1]
                rssiVal = parts[2]
                let hDigits = heapVal.filter { $0.isNumber }
                if let h = Int(hDigits) { heapKb = h }
                let digits = rssiVal.filter { $0.isNumber || $0 == "-" }
                if let n = Int(digits) { rssiNum = n }
            }
        }
        let rssiQual: String
        let wifiColor: Color
        if rssiNum >= -60 {
            rssiQual = "Rất mạnh"
            wifiColor = NexusColors.emerald
        } else if rssiNum >= -72 {
            rssiQual = "Tốt"
            wifiColor = NexusColors.accentCyan
        } else if rssiNum >= -82 {
            rssiQual = "Trung bình"
            wifiColor = Color(hex: 0xF59E0B)
        } else {
            rssiQual = "Yếu"
            wifiColor = Color(hex: 0xEF4444)
        }
        let heapHealthy = heapKb >= 40
        let heapStatus = heapHealthy ? "Ổn định" : "Hơi thấp"
        let heapColor = heapHealthy ? NexusColors.emerald : Color(hex: 0xF59E0B)
        let pmLabel = isEco ? "Tiết kiệm điện" : "Hoạt động"
        let pmSub = isEco ? "DFS • Light Sleep" : "\(cpuVal) • Hiệu năng"
        let pmColor = isEco ? NexusColors.emerald : NexusColors.primary
        let allGood = (rssiNum >= -78 && heapHealthy)
        let bannerText = allGood
            ? "🟢 Thiết bị hoạt động khỏe mạnh"
            : (rssiNum < -78 ? "🟡 Sóng Wi-Fi hơi yếu — nên đặt gần router" : "🟡 Bộ nhớ RAM đang ở mức thấp")
        let bannerColor = allGood ? NexusColors.emerald : Color(hex: 0xF59E0B)
        return (pmLabel, pmSub, pmColor, "\(heapKb) KB trống", heapStatus, heapColor, rssiVal, rssiQual, wifiColor, bannerText, bannerColor)
    }

    var body: some View {
        NavigationView {
            ScrollView {
                VStack(alignment: .leading, spacing: 12) {
                    let m = parsedMetrics
                    let connVal = vm.isLocalNetwork ? "Local LAN" : "Cloud MQTT"
                    let connSub = vm.isLocalNetwork ? "mDNS • Phản hồi nhanh" : "AWS TLS • Từ xa"

                    // Friendly Health Status Banner
                    Text(m.bannerText)
                        .font(.system(size: 12.5, weight: .bold))
                        .foregroundColor(m.bannerColor)
                        .frame(maxWidth: .infinity, alignment: .leading)
                        .padding(.horizontal, 12)
                        .padding(.vertical, 9)
                        .background(NexusColors.cardBackground)
                        .cornerRadius(10)
                        .overlay(RoundedRectangle(cornerRadius: 10).stroke(m.bannerColor.opacity(0.6), lineWidth: 1))

                    // Friendly 2x2 Device Health Grid
                    VStack(spacing: 8) {
                        HStack(spacing: 8) {
                            metricTile(label: "📶 Tín hiệu Wi-Fi", value: m.rssiQual, sub: m.rssiVal, valueColor: m.wifiColor)
                            metricTile(label: "💾 Bộ nhớ (RAM)", value: m.heapText, sub: m.heapStatus, valueColor: m.heapColor)
                        }
                        HStack(spacing: 8) {
                            metricTile(label: "⚡ Năng lượng", value: m.pmLabel, sub: m.pmSub, valueColor: m.pmColor)
                            metricTile(label: "🔒 Đường truyền", value: connVal, sub: connSub, valueColor: NexusColors.primary)
                        }
                    }

                    Text("📈 Mức độ sáng theo thời gian (%)")
                        .font(.system(size: 12, weight: .bold))
                        .foregroundColor(NexusColors.textPrimary)

                    TelemetryLineChartView(points: vm.telemetryHistory)
                        .frame(height: 96)
                        .padding(10)
                        .background(NexusColors.cardBackground)
                        .cornerRadius(12)
                        .overlay(RoundedRectangle(cornerRadius: 12).stroke(NexusColors.cardBorder, lineWidth: 1))

                    Text("📋 Hoạt động gần đây")
                        .font(.system(size: 12, weight: .bold))
                        .foregroundColor(NexusColors.textPrimary)

                    VStack(alignment: .leading, spacing: 5) {
                        ForEach(Array(vm.eventLogHistory.prefix(3)), id: \.self) { entry in
                            Text(entry)
                                .font(.system(size: 11, design: .monospaced))
                                .foregroundColor(NexusColors.textSecondary)
                        }
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(10)
                    .background(NexusColors.cardBackground)
                    .cornerRadius(12)
                    .overlay(RoundedRectangle(cornerRadius: 12).stroke(NexusColors.cardBorder, lineWidth: 1))
                }
                .padding(14)
            }
            .background(NexusColors.background.ignoresSafeArea())
            .navigationTitle("Sức khỏe thiết bị • ESP Insights")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .confirmationAction) {
                    Button("Đóng") { dismiss() }
                }
            }
        }
    }

    private func metricTile(label: String, value: String, sub: String, valueColor: Color = NexusColors.primary) -> some View {
        VStack(alignment: .leading, spacing: 2) {
            Text(label)
                .font(.system(size: 11))
                .foregroundColor(NexusColors.textMuted)
            Text(value)
                .font(.system(size: 14, weight: .bold))
                .foregroundColor(valueColor)
                .lineLimit(1)
                .minimumScaleFactor(0.8)
            Text(sub)
                .font(.system(size: 10, design: .monospaced))
                .foregroundColor(NexusColors.textMuted)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .padding(.horizontal, 10)
        .padding(.vertical, 8)
        .background(NexusColors.cardBackground)
        .cornerRadius(12)
        .overlay(RoundedRectangle(cornerRadius: 12).stroke(NexusColors.cardBorder, lineWidth: 1))
    }
}

// MARK: - User-Approved Live OTA Update Sheet

private struct LiveOtaUpdateSheetView: View {
    @ObservedObject var vm: SmartAquariumViewModel
    let onOpenNodeDetails: () -> Void
    @Environment(\.dismiss) private var dismiss

    @State private var isLoading: Bool = true
    @State private var otaAvailable: Bool = false
    @State private var newFwVersion: String = ""
    @State private var otaJobId: String = ""
    @State private var fileSizeText: String = ""
    @State private var statusTitle: String = "⏳ Đang kiểm tra bản cập nhật..."
    @State private var statusDetail: String = "Đang kết nối ESP RainMaker Cloud..."
    @State private var statusColor: Color = NexusColors.textPrimary
    @State private var isUpdating: Bool = false
    @State private var otaProgress: Int = 0
    @State private var pollTimer: Timer? = nil

    private var baseApiURL: String {
        Configuration.shared.awsConfiguration.baseURL + "/" + Constants.apiVersion
    }

    private var displayCurrentFw: String {
        let raw = vm.fwVersion.trimmingCharacters(in: .whitespacesAndNewlines)
        if raw.isEmpty { return "v1.1" }
        return (raw.hasPrefix("v") || raw.hasPrefix("V")) ? raw : "v\(raw)"
    }

    var body: some View {
        NavigationView {
            VStack(spacing: 14) {
                HStack {
                    Text("Phiên bản hiện tại:")
                        .font(.system(size: 13))
                        .foregroundColor(NexusColors.textMuted)
                    Spacer()
                    Text("\(displayCurrentFw) • Dual OTA")
                        .font(.system(size: 13, weight: .bold, design: .monospaced))
                        .foregroundColor(NexusColors.primary)
                }
                .padding(12)
                .background(NexusColors.cardBackground)
                .cornerRadius(12)
                .overlay(RoundedRectangle(cornerRadius: 12).stroke(NexusColors.cardBorder, lineWidth: 1))

                VStack(alignment: .leading, spacing: 8) {
                    HStack(spacing: 8) {
                        if isLoading || isUpdating {
                            ProgressView()
                                .tint(NexusColors.primary)
                        }
                        Text(statusTitle)
                            .font(.system(size: 14.5, weight: .bold))
                            .foregroundColor(statusColor)
                    }
                    Text(statusDetail)
                        .font(.system(size: 12.5))
                        .foregroundColor(NexusColors.textMuted)
                        .fixedSize(horizontal: false, vertical: true)
                    if isUpdating || otaProgress == 100 {
                        VStack(spacing: 4) {
                            HStack {
                                Text("Tiến trình cập nhật")
                                    .font(.system(size: 11.5))
                                    .foregroundColor(NexusColors.textMuted)
                                Spacer()
                                Text("\(otaProgress)%")
                                    .font(.system(size: 12.5, weight: .bold, design: .monospaced))
                                    .foregroundColor(otaProgress >= 100 ? NexusColors.emerald : NexusColors.primary)
                            }
                            ProgressView(value: Double(otaProgress), total: 100.0)
                                .tint(otaProgress >= 100 ? NexusColors.emerald : NexusColors.primary)
                        }
                        .padding(.top, 4)
                    }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(14)
                .background(NexusColors.cardBackground)
                .cornerRadius(12)
                .overlay(RoundedRectangle(cornerRadius: 12).stroke(NexusColors.cardBorder, lineWidth: 1))

                if otaAvailable && !isUpdating {
                    Button(action: triggerOtaUpdate) {
                        HStack {
                            Image(systemName: "arrow.down.circle.fill")
                            Text("Cập nhật ngay (\(newFwVersion))")
                                .fontWeight(.bold)
                        }
                        .frame(maxWidth: .infinity)
                        .padding(.vertical, 13)
                        .background(NexusColors.primary)
                        .foregroundColor(.white)
                        .cornerRadius(12)
                    }
                }

                HStack(spacing: 10) {
                    Button(action: checkOtaUpdate) {
                        Text("Kiểm tra lại")
                            .font(.system(size: 13, weight: .semibold))
                            .frame(maxWidth: .infinity)
                            .padding(.vertical, 10)
                            .background(NexusColors.cardBackground)
                            .foregroundColor(NexusColors.textPrimary)
                            .cornerRadius(10)
                            .overlay(RoundedRectangle(cornerRadius: 10).stroke(NexusColors.cardBorder, lineWidth: 1))
                    }
                    .disabled(isLoading || isUpdating)

                    Button(action: {
                        dismiss()
                        DispatchQueue.main.asyncAfter(deadline: .now() + 0.3) { onOpenNodeDetails() }
                    }) {
                        Text("Chi tiết Node")
                            .font(.system(size: 13, weight: .semibold))
                            .frame(maxWidth: .infinity)
                            .padding(.vertical, 10)
                            .background(NexusColors.cardBackground)
                            .foregroundColor(NexusColors.textPrimary)
                            .cornerRadius(10)
                            .overlay(RoundedRectangle(cornerRadius: 10).stroke(NexusColors.cardBorder, lineWidth: 1))
                    }
                }

                Spacer()
            }
            .padding(16)
            .background(NexusColors.background.ignoresSafeArea())
            .navigationTitle("Cập nhật Firmware (OTA)")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .confirmationAction) {
                    Button("Đóng") { dismiss() }
                }
            }
            .onAppear { checkOtaUpdate() }
            .onDisappear { pollTimer?.invalidate(); pollTimer = nil }
        }
    }

    private func authorizedOtaRequest(urlStr: String, method: String, body: [String: Any]? = nil, completion: @escaping (Data?, String?) -> Void) {
        ESPExtendUserSessionWorker().checkUserSession { accessToken, _ in
            guard let token = accessToken, !token.isEmpty else {
                completion(nil, "Phiên đăng nhập Cloud đã hết hạn. Vui lòng đăng nhập lại.")
                return
            }
            guard let url = URL(string: urlStr) else {
                completion(nil, "URL OTA không hợp lệ.")
                return
            }
            var req = URLRequest(url: url)
            req.httpMethod = method
            req.timeoutInterval = 15
            req.setValue(token, forHTTPHeaderField: "Authorization")
            req.setValue("application/json", forHTTPHeaderField: "Accept")
            if let body = body, let jsonData = try? JSONSerialization.data(withJSONObject: body) {
                req.setValue("application/json", forHTTPHeaderField: "Content-Type")
                req.httpBody = jsonData
            }
            URLSession.shared.dataTask(with: req) { data, response, error in
                if let error = error {
                    completion(nil, error.localizedDescription)
                    return
                }
                if let http = response as? HTTPURLResponse, !(200...299).contains(http.statusCode) {
                    let msg = data.flatMap { String(data: $0, encoding: .utf8) } ?? "HTTP \(http.statusCode)"
                    completion(nil, "HTTP \(http.statusCode): \(msg)")
                    return
                }
                completion(data, nil)
            }.resume()
        }
    }

    private func checkOtaUpdate() {
        guard let nodeId = vm.device.node?.node_id, !nodeId.isEmpty else {
            statusTitle = "⚠️ Không xác định được Node ID"
            isLoading = false
            return
        }
        isLoading = true
        otaAvailable = false
        otaProgress = 0
        statusTitle = "⏳ Đang kiểm tra bản cập nhật mới..."
        statusDetail = "Đang kết nối ESP RainMaker Cloud..."
        statusColor = NexusColors.textPrimary
        vm.refreshNodeInfo()

        let url = "\(baseApiURL)/user/nodes/ota_update?node_id=\(nodeId)"
        authorizedOtaRequest(urlStr: url, method: "GET") { data, errMsg in
            DispatchQueue.main.async {
                self.isLoading = false
                if let errMsg = errMsg {
                    self.statusTitle = "⚠️ Không thể kiểm tra bản cập nhật"
                    self.statusColor = Color(hex: 0xF59E0B)
                    self.statusDetail = errMsg
                    return
                }
                guard let data = data,
                      let json = try? JSONSerialization.jsonObject(with: data) as? [String: Any] else {
                    self.statusTitle = "✅ Thiết bị đang ở phiên bản mới nhất (\(self.displayCurrentFw))"
                    self.statusColor = NexusColors.emerald
                    self.statusDetail = "Chưa có bản cập nhật mới nào chờ phê duyệt trên Dashboard."
                    return
                }
                let availBool = (json["ota_available"] as? Bool)
                    ?? ((json["ota_available"] as? NSNumber)?.boolValue)
                    ?? ((json["ota_available"] as? String)?.lowercased() == "true")
                let statusStr = ((json["status"] as? String) ?? "").lowercased()
                let fw = (json["fw_version"] as? String) ?? ""
                let jobId = (json["ota_job_id"] as? String) ?? (json["job_id"] as? String) ?? ""
                let desc = ((json["description"] as? String) ?? "").trimmingCharacters(in: .whitespacesAndNewlines)
                let sizeBytes = (json["file_size"] as? NSNumber)?.doubleValue ?? 0
                let sizeStr = sizeBytes > 0 ? String(format: "%.2f MB", sizeBytes / (1024.0 * 1024.0)) : ""

                let isReady = (availBool || statusStr == "available" || !fw.isEmpty) && !jobId.isEmpty
                if isReady {
                    let verLabel = fw.isEmpty ? "bản mới" : ((fw.hasPrefix("v") || fw.hasPrefix("V")) ? fw : "v\(fw)")
                    self.otaAvailable = true
                    self.newFwVersion = verLabel
                    self.otaJobId = jobId
                    self.fileSizeText = sizeStr
                    self.statusTitle = "🎉 Đã có phiên bản mới: \(verLabel)"
                    self.statusColor = NexusColors.emerald
                    var detail = "Phiên bản hiện tại: \(self.displayCurrentFw)  →  Mới: \(verLabel)"
                    if !sizeStr.isEmpty { detail += " (\(sizeStr))" }
                    if !desc.isEmpty { detail += "\nGhi chú: \(desc)" }
                    detail += "\nBấm \"Cập nhật ngay\" để tải xuống ESP32-C3."
                    self.statusDetail = detail
                    if !NexusLocalNotifier.notifiedOtaJobIds.contains(jobId) {
                        NexusLocalNotifier.notifiedOtaJobIds.insert(jobId)
                        NexusLocalNotifier.send(
                            id: "nexus_ota_avail_\(jobId)",
                            title: "🎉 Có bản cập nhật Firmware mới (\(verLabel))",
                            body: "\(self.vm.deviceName) đã có phiên bản \(verLabel) sẵn sàng cập nhật qua OTA."
                        )
                    }
                } else {
                    self.statusTitle = "✅ Thiết bị đang ở phiên bản mới nhất (\(self.displayCurrentFw))"
                    self.statusColor = NexusColors.emerald
                    self.statusDetail = "Chưa có bản cập nhật mới nào chờ phê duyệt trên ESP RainMaker Dashboard."
                }
            }
        }
    }

    private func triggerOtaUpdate() {
        guard let nodeId = vm.device.node?.node_id, !otaJobId.isEmpty else { return }
        isUpdating = true
        otaProgress = 5
        statusTitle = "🚀 Đang gửi xác nhận cập nhật..."
        statusColor = NexusColors.primary
        statusDetail = "Đang kích hoạt OTA Job xuống ESP32-C3..."

        let url = "\(baseApiURL)/user/nodes/ota_update"
        let params: [String: Any] = ["node_id": nodeId, "ota_job_id": otaJobId]
        authorizedOtaRequest(urlStr: url, method: "POST", body: params) { _, errMsg in
            DispatchQueue.main.async {
                if let errMsg = errMsg {
                    self.isUpdating = false
                    self.statusTitle = "❌ Gửi lệnh OTA thất bại"
                    self.statusColor = Color(hex: 0xEF4444)
                    self.statusDetail = errMsg
                    return
                }
                self.statusTitle = "⬇️ Đã xác nhận! Đang tải Firmware \(self.newFwVersion)..."
                self.statusDetail = "Đèn hồ cá sẽ thở màu Tím chậm trong lúc tải (~30–60 giây). Không rút nguồn điện."
                self.startPollingOtaStatus(nodeId: nodeId)
            }
        }
    }

    private func startPollingOtaStatus(nodeId: String) {
        pollTimer?.invalidate()
        pollTimer = Timer.scheduledTimer(withTimeInterval: 3.0, repeats: true) { _ in
            let jobParam = self.otaJobId.isEmpty ? "" : "&ota_job_id=\(self.otaJobId)"
            let url = "\(self.baseApiURL)/user/nodes/ota_status?node_id=\(nodeId)\(jobParam)"
            self.authorizedOtaRequest(urlStr: url, method: "GET") { data, _ in
                guard let data = data,
                      let json = try? JSONSerialization.jsonObject(with: data) as? [String: Any] else { return }
                let st = ((json["status"] as? String) ?? "").lowercased()
                let info = (json["additional_info"] as? String) ?? ""
                DispatchQueue.main.async {
                    if st.contains("success") {
                        self.pollTimer?.invalidate()
                        self.pollTimer = nil
                        self.otaAvailable = false
                        self.otaProgress = max(self.otaProgress, 92)
                        User.shared.localServices.removeValue(forKey: nodeId)
                        self.statusTitle = "🔄 Đang khởi động lại sang \(self.newFwVersion)... (\(self.otaProgress)%)"
                        self.statusColor = NexusColors.primary
                        self.statusDetail = "Đã tải xong firmware. Đang chờ đèn khởi động vào \(self.newFwVersion) và kết nối lại Cloud (~15–20 giây)..."
                        self.waitForNewFirmwareBoot(nodeId: nodeId, targetVersion: self.newFwVersion, attempt: 0)
                    } else if st.contains("fail") || st.contains("reject") {
                        self.pollTimer?.invalidate()
                        self.pollTimer = nil
                        self.isUpdating = false
                        self.otaProgress = 0
                        self.statusTitle = "❌ Cập nhật OTA thất bại (\(st))"
                        self.statusColor = Color(hex: 0xEF4444)
                        self.statusDetail = info.isEmpty ? "Thiết bị vẫn an toàn ở bản cũ (Auto Rollback)." : info
                    } else if st.contains("in-progress") {
                        if let pct = self.extractPercent(from: info) {
                            let scaled = min(90, max(self.otaProgress, Int(Double(pct) * 0.90)))
                            self.otaProgress = scaled
                        } else if info.lowercased().contains("complete") {
                            self.otaProgress = max(self.otaProgress, 90)
                        } else {
                            self.otaProgress = min(85, max(self.otaProgress + 3, 10))
                        }
                        self.statusTitle = "⬇️ Đang tải Firmware \(self.newFwVersion)... \(self.otaProgress)%"
                        self.statusDetail = "Đèn đang thở màu Tím chậm — vui lòng không rút nguồn điện."
                    }
                }
            }
        }
    }

    private func extractPercent(from text: String) -> Int? {
        guard let range = text.range(of: #"\d+(?=%)"#, options: .regularExpression) else { return nil }
        return Int(text[range])
    }

    private func normalizedVer(_ v: String) -> String {
        let trimmed = v.trimmingCharacters(in: .whitespacesAndNewlines)
        if trimmed.hasPrefix("v") || trimmed.hasPrefix("V") {
            return String(trimmed.dropFirst())
        }
        return trimmed
    }

    private func waitForNewFirmwareBoot(nodeId: String, targetVersion: String, attempt: Int) {
        let targetClean = normalizedVer(targetVersion)
        let delay: Double = (attempt == 0) ? 10.0 : 3.0
        DispatchQueue.main.asyncAfter(deadline: .now() + delay) {
            self.vm.refreshNodeInfo {
                let currentClean = self.normalizedVer(self.vm.fwVersion)
                let matched = !targetClean.isEmpty && currentClean == targetClean
                if matched {
                    self.otaProgress = 100
                    self.isUpdating = false
                    self.statusTitle = "✅ Cập nhật thành công lên \(targetVersion)! (100%)"
                    self.statusColor = NexusColors.emerald
                    self.statusDetail = "Đèn đã chuyển sang \(targetVersion), nháy Xanh ngọc xác nhận và sẵn sàng điều khiển ngay bây giờ."
                    NexusLocalNotifier.send(
                        id: "nexus_ota_done_\(targetVersion)",
                        title: "✅ Cập nhật OTA thành công (\(targetVersion))",
                        body: "\(self.vm.deviceName) đã chuyển sang \(targetVersion) và sẵn sàng điều khiển bình thường."
                    )
                    self.vm.refreshParams(force: true)
                } else if attempt < 18 {
                    self.otaProgress = min(98, max(self.otaProgress, 92 + attempt / 3))
                    self.statusTitle = "🔄 Đang khởi động lại sang \(targetVersion)... (\(self.otaProgress)%)"
                    self.waitForNewFirmwareBoot(nodeId: nodeId, targetVersion: targetVersion, attempt: attempt + 1)
                } else {
                    self.isUpdating = false
                    self.statusTitle = "⚠️ Đã tải xong \(targetVersion), đang chờ đồng bộ"
                    self.statusColor = Color(hex: 0xF59E0B)
                    self.statusDetail = "Thiết bị đang hoàn tất khởi động lại. Bấm \"Kiểm tra lại\" sau vài giây để cập nhật phiên bản."
                }
            }
        }
    }
}

private struct TelemetryLineChartView: View {
    let points: [Int]

    var body: some View {
        GeometryReader { geo in
            let w = geo.size.width
            let h = geo.size.height
            let leftPad: CGFloat = 30
            let chartW = max(1, w - leftPad - 8)
            let chartH = max(1, h - 22)
            let safePoints = points.count >= 2 ? points : [50, 50]

            ZStack(alignment: .topLeading) {
                ForEach([100, 50, 0], id: \.self) { level in
                    let y = 6 + chartH * (1 - CGFloat(level) / 100.0)
                    Path { p in
                        p.move(to: CGPoint(x: leftPad, y: y))
                        p.addLine(to: CGPoint(x: w - 8, y: y))
                    }
                    .stroke(NexusColors.cardBorder, lineWidth: 1)

                    Text("\(level)%")
                        .font(.system(size: 9, design: .monospaced))
                        .foregroundColor(NexusColors.textMuted)
                        .position(x: 14, y: y)
                }

                Path { path in
                    for (i, val) in safePoints.enumerated() {
                        let x = leftPad + chartW * CGFloat(i) / CGFloat(safePoints.count - 1)
                        let y = 6 + chartH * (1 - CGFloat(val) / 100.0)
                        if i == 0 {
                            path.move(to: CGPoint(x: x, y: 6 + chartH))
                            path.addLine(to: CGPoint(x: x, y: y))
                        } else {
                            path.addLine(to: CGPoint(x: x, y: y))
                        }
                    }
                    let lastX = leftPad + chartW
                    path.addLine(to: CGPoint(x: lastX, y: 6 + chartH))
                    path.closeSubpath()
                }
                .fill(NexusColors.accentCyan.opacity(0.18))

                Path { path in
                    for (i, val) in safePoints.enumerated() {
                        let x = leftPad + chartW * CGFloat(i) / CGFloat(safePoints.count - 1)
                        let y = 6 + chartH * (1 - CGFloat(val) / 100.0)
                        if i == 0 {
                            path.move(to: CGPoint(x: x, y: y))
                        } else {
                            path.addLine(to: CGPoint(x: x, y: y))
                        }
                    }
                }
                .stroke(NexusColors.primary, style: StrokeStyle(lineWidth: 2, lineCap: .round, lineJoin: .round))

                ForEach(Array(safePoints.enumerated()), id: \.offset) { i, val in
                    let x = leftPad + chartW * CGFloat(i) / CGFloat(safePoints.count - 1)
                    let y = 6 + chartH * (1 - CGFloat(val) / 100.0)
                    Circle()
                        .fill(NexusColors.accentCyan)
                        .frame(width: 6, height: 6)
                        .position(x: x, y: y)
                }
            }
        }
    }
}

// MARK: - Voice Control Sheet (Native Vietnamese Speech + Quick Commands)

private final class SpeechCommandRecognizer: ObservableObject {
    @Published var isListening = false
    @Published var recognizedText = ""
    @Published var statusNote = "Nhấn micro và nói lệnh tiếng Việt (VD: \"Chế độ thủy sinh\", \"Sóng nước\", \"Tắt đèn\")"

    private let audioEngine = AVAudioEngine()
    private var recognitionRequest: SFSpeechAudioBufferRecognitionRequest?
    private var recognitionTask: SFSpeechRecognitionTask?
    private let recognizer = SFSpeechRecognizer(locale: Locale(identifier: "vi-VN"))

    func toggleListening(onFinalCommand: @escaping (String) -> Void) {
        if isListening {
            stopListening()
            if !recognizedText.isEmpty {
                onFinalCommand(recognizedText)
            }
            return
        }

        SFSpeechRecognizer.requestAuthorization { [weak self] authStatus in
            DispatchQueue.main.async {
                guard let self = self else { return }
                guard authStatus == .authorized else {
                    self.statusNote = "Chưa có quyền nhận diện giọng nói. Bạn có thể chọn nhanh lệnh bên dưới."
                    return
                }
                AVAudioSession.sharedInstance().requestRecordPermission { granted in
                    DispatchQueue.main.async {
                        if granted {
                            self.startAudioRecognition()
                        } else {
                            self.statusNote = "Chưa có quyền micro. Bạn có thể chọn nhanh lệnh bên dưới."
                        }
                    }
                }
            }
        }
    }

    private func startAudioRecognition() {
        stopListening()
        guard let recognizer = recognizer, recognizer.isAvailable else {
            statusNote = "Nhận diện giọng nói chưa sẵn sàng trên thiết bị."
            return
        }

        do {
            let session = AVAudioSession.sharedInstance()
            try session.setCategory(.record, mode: .measurement, options: .duckOthers)
            try session.setActive(true, options: .notifyOthersOnDeactivation)

            let request = SFSpeechAudioBufferRecognitionRequest()
            request.shouldReportPartialResults = true
            recognitionRequest = request

            let inputNode = audioEngine.inputNode
            let format = inputNode.outputFormat(forBus: 0)
            inputNode.removeTap(onBus: 0)
            inputNode.installTap(onBus: 0, bufferSize: 1024, format: format) { buffer, _ in
                request.append(buffer)
            }

            audioEngine.prepare()
            try audioEngine.start()
            isListening = true
            recognizedText = ""
            statusNote = "Đang nghe... Nhấn lại micro để thực thi lệnh"

            recognitionTask = recognizer.recognitionTask(with: request) { [weak self] result, error in
                DispatchQueue.main.async {
                    if let result = result {
                        self?.recognizedText = result.bestTranscription.formattedString
                    }
                    if error != nil {
                        self?.stopListening()
                    }
                }
            }
        } catch {
            statusNote = "Không thể mở micro: \(error.localizedDescription)"
            stopListening()
        }
    }

    func stopListening() {
        if audioEngine.isRunning {
            audioEngine.stop()
            audioEngine.inputNode.removeTap(onBus: 0)
        }
        recognitionRequest?.endAudio()
        recognitionTask?.cancel()
        recognitionRequest = nil
        recognitionTask = nil
        isListening = false
    }
}

private struct VoiceControlSheetView: View {
    @ObservedObject var vm: SmartAquariumViewModel
    @StateObject private var speech = SpeechCommandRecognizer()
    @Environment(\.dismiss) private var dismiss

    private let quickCommands: [(title: String, command: String)] = [
        ("💡 Bật đèn hồ cá", "Bật đèn"),
        ("🌿 Chế độ Thủy sinh (Plant Growth)", "Chế độ thủy sinh"),
        ("🌅 Chế độ Bình minh / Hoàng hôn", "Chế độ bình minh"),
        ("🌙 Chế độ Ánh trăng (Moonlight)", "Ánh trăng"),
        ("🌊 Hiệu ứng Sóng nước (Shimmer)", "Sóng nước"),
        ("⛈️ Hiệu ứng Mưa giông (Storm)", "Mưa giông"),
        ("☀️ Độ sáng 80%", "Độ sáng 80%"),
        ("🌙 Tắt đèn", "Tắt đèn")
    ]

    var body: some View {
        NavigationView {
            VStack(spacing: 14) {
                VStack(spacing: 10) {
                    Button(action: {
                        speech.toggleListening { command in
                            vm.handleVoiceCommand(command)
                            dismiss()
                        }
                    }) {
                        ZStack {
                            Circle()
                                .fill(speech.isListening ? NexusColors.alertRed : NexusColors.primary)
                                .frame(width: 72, height: 72)
                                .shadow(color: (speech.isListening ? NexusColors.alertRed : NexusColors.primary).opacity(0.45), radius: 10, y: 4)
                            Image(systemName: speech.isListening ? "stop.fill" : "mic.fill")
                                .font(.system(size: 28, weight: .bold))
                                .foregroundColor(speech.isListening ? .white : Color(hex: 0x041B24))
                        }
                    }

                    Text(speech.recognizedText.isEmpty ? speech.statusNote : "\"\(speech.recognizedText)\"")
                        .font(.system(size: 13, weight: speech.recognizedText.isEmpty ? .regular : .semibold))
                        .foregroundColor(speech.recognizedText.isEmpty ? NexusColors.textMuted : NexusColors.accentCyan)
                        .multilineTextAlignment(.center)
                        .padding(.horizontal, 16)
                }
                .padding(.top, 12)

                List {
                    Section(header: Text("Lệnh nhanh")) {
                        ForEach(quickCommands, id: \.title) { item in
                            Button(item.title) {
                                speech.stopListening()
                                vm.handleVoiceCommand(item.command)
                                dismiss()
                            }
                            .foregroundColor(NexusColors.textPrimary)
                        }
                    }
                }
                .listStyle(.insetGrouped)
            }
            .background(NexusColors.background)
            .navigationTitle("🎙️ Điều khiển giọng nói")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .cancellationAction) {
                    Button("Đóng") {
                        speech.stopListening()
                        dismiss()
                    }
                }
            }
            .onDisappear {
                speech.stopListening()
            }
        }
    }
}

// MARK: - Hosting UIViewController

class SmartAquariumDeviceViewController: UIViewController {
    private let viewModel: SmartAquariumViewModel
    private var pollingTimer: Timer?

    init(device: Device) {
        self.viewModel = SmartAquariumViewModel(device: device)
        super.init(nibName: nil, bundle: nil)
    }

    required init?(coder: NSCoder) {
        fatalError("init(coder:) has not been implemented")
    }

    override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = UIColor { trait in
            trait.userInterfaceStyle == .dark
                ? UIColor(red: 11 / 255, green: 16 / 255, blue: 27 / 255, alpha: 1)
                : UIColor(red: 243 / 255, green: 246 / 255, blue: 250 / 255, alpha: 1)
        }

        let rootView = SmartAquariumControlView(
            vm: viewModel,
            onBack: { [weak self] in
                self?.navigationController?.popViewController(animated: true)
            },
            onOpenNodeDetails: { [weak self] in
                self?.openNodeDetails()
            }
        )

        let hostingController = UIHostingController(rootView: rootView)
        addChild(hostingController)
        hostingController.view.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(hostingController.view)
        NSLayoutConstraint.activate([
            hostingController.view.topAnchor.constraint(equalTo: view.topAnchor),
            hostingController.view.bottomAnchor.constraint(equalTo: view.bottomAnchor),
            hostingController.view.leadingAnchor.constraint(equalTo: view.leadingAnchor),
            hostingController.view.trailingAnchor.constraint(equalTo: view.trailingAnchor)
        ])
        hostingController.didMove(toParent: self)
    }

    override func viewWillAppear(_ animated: Bool) {
        super.viewWillAppear(animated)
        navigationController?.setNavigationBarHidden(true, animated: animated)
        tabBarController?.tabBar.isHidden = true
        viewModel.refreshNodeInfo()
        startPolling()
        NotificationCenter.default.addObserver(self, selector: #selector(appEnterForeground), name: UIApplication.willEnterForegroundNotification, object: nil)
        NotificationCenter.default.addObserver(self, selector: #selector(appEnterBackground), name: UIApplication.didEnterBackgroundNotification, object: nil)
        NotificationCenter.default.addObserver(self, selector: #selector(localNetworkUpdated), name: Notification.Name(Constants.uiViewUpdateNotification), object: nil)
    }

    override func viewWillDisappear(_ animated: Bool) {
        super.viewWillDisappear(animated)
        stopPolling()
        NotificationCenter.default.removeObserver(self)
    }

    private func startPolling() {
        stopPolling()
        pollingTimer = Timer.scheduledTimer(withTimeInterval: 5.0, repeats: true) { [weak self] _ in
            self?.viewModel.refreshParams()
        }
    }

    private func stopPolling() {
        pollingTimer?.invalidate()
        pollingTimer = nil
    }

    @objc private func localNetworkUpdated() {
        DispatchQueue.main.async {
            self.viewModel.syncFromDevice()
        }
    }

    @objc private func appEnterForeground() {
        if Configuration.shared.appConfiguration.supportLocalControl {
            User.shared.startServiceDiscovery()
        }
        startPolling()
        viewModel.refreshNodeInfo()
    }

    @objc private func appEnterBackground() {
        stopPolling()
    }

    private func openNodeDetails() {
        guard let nodeId = viewModel.device.node?.node_id,
              let currentNode = User.shared.associatedNodeList?.first(where: { $0.node_id == nodeId }) else {
            return
        }
        let deviceStoryboard = UIStoryboard(name: "DeviceDetail", bundle: nil)
        if let destination = deviceStoryboard.instantiateViewController(withIdentifier: "nodeDetailsVC") as? NodeDetailsViewController {
            destination.currentNode = currentNode
            navigationController?.pushViewController(destination, animated: true)
        }
    }

    static func shouldHandle(device: Device) -> Bool {
        if let type = device.type?.lowercased(), type.contains("light") {
            return true
        }
        let paramNames = (device.params ?? []).compactMap { $0.name?.lowercased() }
        return paramNames.contains("aquarium mode") ||
               paramNames.contains("light effect") ||
               paramNames.contains("hue") ||
               paramNames.contains("brightness")
    }
}
