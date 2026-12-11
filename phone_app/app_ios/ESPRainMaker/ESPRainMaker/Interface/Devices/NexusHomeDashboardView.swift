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
//  NexusHomeDashboardView.swift
//  ESPRainMaker
//

import SwiftUI
import UIKit

// MARK: - Home Dashboard Color Tokens (Adaptive Day/Night synced with Android)

private enum HomeTheme {
    private static func dynamic(dark: UInt32, light: UInt32) -> Color {
        return Color(UIColor { trait in
            let hex = trait.userInterfaceStyle == .dark ? dark : light
            let r = CGFloat((hex >> 16) & 0xFF) / 255.0
            let g = CGFloat((hex >> 8) & 0xFF) / 255.0
            let b = CGFloat(hex & 0xFF) / 255.0
            return UIColor(red: r, green: g, blue: b, alpha: 1.0)
        })
    }

    static let bg = dynamic(dark: 0x0B101B, light: 0xF3F6FA)
    static let cardBg = dynamic(dark: 0x151D2E, light: 0xFFFFFF)
    static let cardBorder = dynamic(dark: 0x24334C, light: 0xDCE6F2)
    static let cyan = dynamic(dark: 0x00E5FF, light: 0x0284C7)
    static let cyanBright = dynamic(dark: 0x00F0FF, light: 0x0369A1)
    static let cyanBg = dynamic(dark: 0x103647, light: 0xE0F2FE)
    static let chipInactive = dynamic(dark: 0x1A2334, light: 0xF1F5F9)
    static let chipBorder = dynamic(dark: 0x2A3950, light: 0xCBD5E1)
    static let onCyan = dynamic(dark: 0x04151F, light: 0xFFFFFF)
    static let emerald = dynamic(dark: 0x34D399, light: 0x059669)
    static let alertRed = dynamic(dark: 0xFF6B7F, light: 0xDC2626)
    static let textPrimary = dynamic(dark: 0xF1F5F9, light: 0x0F172A)
    static let textSecondary = dynamic(dark: 0x94A3B8, light: 0x64748B)
}

// MARK: - Device Card Snapshot Model

struct NexusDeviceItem: Identifiable {
    let id: String
    let device: Device
    let displayName: String
    let isOnline: Bool
    let isLocal: Bool
    let isPowerOn: Bool
    let brightness: Int?
    let aquariumMode: String?
    let powerParamName: String?
}

// MARK: - Home Dashboard ViewModel

final class NexusHomeViewModel: ObservableObject {
    @Published var items: [NexusDeviceItem] = []
    @Published var groupNames: [String] = ["Tất cả"]
    @Published var selectedGroupIndex: Int = 0
    @Published var onlineCount: Int = 0
    @Published var isLoading: Bool = false
    @Published var toastMessage: String? = nil

    private var toastWork: DispatchWorkItem?

    func syncFromUser() {
        let groups = NodeGroupManager.shared.nodeGroups
        groupNames = ["Tất cả"] + groups.map { $0.group_name ?? "Nhóm" }
        if selectedGroupIndex >= groupNames.count {
            selectedGroupIndex = 0
        }

        let sourceNodes: [Node]
        if selectedGroupIndex == 0 {
            sourceNodes = User.shared.associatedNodeList ?? []
        } else {
            let groupIdx = selectedGroupIndex - 1
            sourceNodes = (groupIdx < groups.count ? groups[groupIdx].nodeList : nil) ?? []
        }

        var mapped: [NexusDeviceItem] = []
        var onlineNodes = 0

        for node in sourceNodes {
            let nodeOnline = node.isConnected || node.localNetwork
            if nodeOnline { onlineNodes += 1 }
            for dev in node.devices ?? [] {
                var isPowerOn = false
                var powerKey: String? = dev.primary
                var brightnessVal: Int? = nil
                var modeVal: String? = nil

                for p in dev.params ?? [] {
                    let pname = (p.name ?? "").lowercased()
                    let ptype = (p.type ?? "").lowercased()
                    if pname == "aquarium mode", let s = p.value as? String {
                        modeVal = s
                    } else if pname.contains("bright") || ptype.contains("bright") {
                        if let i = p.value as? Int { brightnessVal = i }
                        else if let f = p.value as? Float { brightnessVal = Int(f) }
                        else if let d = p.value as? Double { brightnessVal = Int(d) }
                    } else if pname != "power mode", (pname.contains("power") || ptype.contains("power")) {
                        powerKey = p.name
                        if let b = p.value as? Bool { isPowerOn = b }
                    }
                }

                let uid = "\(node.node_id ?? UUID().uuidString)_\(dev.name ?? "")"
                mapped.append(NexusDeviceItem(
                    id: uid,
                    device: dev,
                    displayName: dev.getDeviceName() ?? dev.name ?? "Thiết bị",
                    isOnline: node.isConnected,
                    isLocal: node.localNetwork,
                    isPowerOn: isPowerOn,
                    brightness: brightnessVal,
                    aquariumMode: modeVal,
                    powerParamName: powerKey
                ))
            }
        }

        onlineCount = onlineNodes
        items = mapped
    }

    func selectGroup(_ index: Int) {
        selectedGroupIndex = index
        syncFromUser()
    }

    func toggleDevice(_ item: NexusDeviceItem) {
        guard let nodeId = item.device.node?.node_id,
              let devName = item.device.name,
              let key = item.powerParamName else { return }
        let targetState = !item.isPowerOn
        if let param = item.device.params?.first(where: { $0.name == key }) {
            param.value = targetState
        }
        syncFromUser()
        NetworkManager.shared.setDeviceParam(nodeID: nodeId, parameter: [devName: [key: targetState]]) { [weak self] result in
            DispatchQueue.main.async {
                if case .failure = result {
                    self?.showToast("Cập nhật \(item.displayName) thất bại")
                }
            }
        }
    }

    func toggleAll(turnOn: Bool) {
        guard !items.isEmpty else {
            showToast("Chưa có thiết bị nào để điều khiển")
            return
        }
        var sentCount = 0
        for item in items {
            guard let nodeId = item.device.node?.node_id,
                  let devName = item.device.name,
                  let key = item.powerParamName else { continue }
            if let param = item.device.params?.first(where: { $0.name == key }) {
                param.value = turnOn
            }
            sentCount += 1
            NetworkManager.shared.setDeviceParam(nodeID: nodeId, parameter: [devName: [key: turnOn]]) { _ in }
        }
        syncFromUser()
        showToast(turnOn ? "⚡ Đã bật \(sentCount) thiết bị" : "⏻ Đã tắt \(sentCount) thiết bị")
    }

    func showToast(_ message: String) {
        toastWork?.cancel()
        withAnimation(.easeInOut(duration: 0.2)) {
            toastMessage = message
        }
        let work = DispatchWorkItem { [weak self] in
            withAnimation(.easeInOut(duration: 0.2)) {
                self?.toastMessage = nil
            }
        }
        toastWork = work
        DispatchQueue.main.asyncAfter(deadline: .now() + 2.2, execute: work)
    }
}

// MARK: - SwiftUI Home Dashboard (Matching Android fragment_devices.xml)

struct NexusHomeDashboardView: View {
    @ObservedObject var vm: NexusHomeViewModel
    let onSelectDevice: (Device) -> Void
    let onAddDevice: () -> Void
    let onRefresh: () -> Void
    let onManageGroups: () -> Void

    private let columns = [
        GridItem(.flexible(), spacing: 12),
        GridItem(.flexible(), spacing: 12)
    ]

    var body: some View {
        ZStack(alignment: .bottomTrailing) {
            HomeTheme.bg.ignoresSafeArea()

            VStack(spacing: 0) {
                headerSection
                if vm.groupNames.count > 1 {
                    groupTabsSection
                }

                ScrollView(showsIndicators: false) {
                    if vm.items.isEmpty {
                        emptyStateCard
                            .padding(.horizontal, 16)
                            .padding(.top, 28)
                    } else {
                        LazyVGrid(columns: columns, spacing: 12) {
                            ForEach(vm.items) { item in
                                deviceCard(item)
                            }
                        }
                        .padding(.horizontal, 16)
                        .padding(.top, 12)
                        .padding(.bottom, 96)
                    }
                }
                .refreshable {
                    onRefresh()
                }
            }

            // Floating Add Device Button (Cyan FAB matching Android)
            Button(action: {
                UIImpactFeedbackGenerator(style: .medium).impactOccurred()
                onAddDevice()
            }) {
                Image(systemName: "plus")
                    .font(.system(size: 22, weight: .bold))
                    .foregroundColor(HomeTheme.onCyan)
                    .frame(width: 56, height: 56)
                    .background(HomeTheme.cyanBright)
                    .clipShape(Circle())
                    .shadow(color: HomeTheme.cyan.opacity(0.45), radius: 10, y: 4)
            }
            .padding(.trailing, 20)
            .padding(.bottom, 20)

            // Floating Toast
            if let toast = vm.toastMessage {
                HStack {
                    Spacer()
                    Text(toast)
                        .font(.system(size: 12, weight: .semibold))
                        .foregroundColor(HomeTheme.textPrimary)
                        .padding(.horizontal, 16)
                        .padding(.vertical, 10)
                        .background(HomeTheme.cyanBg)
                        .overlay(Capsule().stroke(HomeTheme.cyan.opacity(0.7), lineWidth: 1))
                        .clipShape(Capsule())
                        .shadow(color: Color.black.opacity(0.4), radius: 8, y: 4)
                    Spacer()
                }
                .padding(.bottom, 90)
                .transition(.move(edge: .bottom).combined(with: .opacity))
            }
        }
    }

    private var headerSection: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack {
                Text("Thiết bị của tôi")
                    .font(.system(size: 22, weight: .bold))
                    .foregroundColor(HomeTheme.textPrimary)

                Spacer()

                Text("● \(vm.onlineCount) ONLINE")
                    .font(.system(size: 11, weight: .bold, design: .monospaced))
                    .foregroundColor(HomeTheme.cyan)
                    .padding(.horizontal, 10)
                    .padding(.vertical, 5)
                    .background(HomeTheme.cyanBg)
                    .overlay(Capsule().stroke(HomeTheme.cyan.opacity(0.5), lineWidth: 1))
                    .clipShape(Capsule())

                Button(action: onManageGroups) {
                    Image(systemName: "ellipsis.circle")
                        .font(.system(size: 20))
                        .foregroundColor(HomeTheme.textSecondary)
                }
                .padding(.leading, 6)
            }

            // Quick Action Chips: ⚡ Bật tất cả & ⏻ Tắt tất cả
            HStack(spacing: 10) {
                Button(action: {
                    UIImpactFeedbackGenerator(style: .medium).impactOccurred()
                    vm.toggleAll(turnOn: true)
                }) {
                    Text("⚡ Bật tất cả")
                        .font(.system(size: 12, weight: .bold))
                        .foregroundColor(HomeTheme.onCyan)
                        .padding(.horizontal, 16)
                        .padding(.vertical, 8)
                        .background(HomeTheme.cyan)
                        .clipShape(Capsule())
                }
                .buttonStyle(.plain)

                Button(action: {
                    UIImpactFeedbackGenerator(style: .light).impactOccurred()
                    vm.toggleAll(turnOn: false)
                }) {
                    Text("⏻ Tắt tất cả")
                        .font(.system(size: 12, weight: .bold))
                        .foregroundColor(HomeTheme.textPrimary)
                        .padding(.horizontal, 14)
                        .padding(.vertical, 8)
                        .background(HomeTheme.chipInactive)
                        .overlay(Capsule().stroke(HomeTheme.chipBorder, lineWidth: 1))
                        .clipShape(Capsule())
                }
                .buttonStyle(.plain)

                Spacer()

                if vm.isLoading {
                    ProgressView()
                        .tint(HomeTheme.cyan)
                }
            }
        }
        .padding(.horizontal, 16)
        .padding(.top, 12)
        .padding(.bottom, 8)
    }

    private var groupTabsSection: some View {
        ScrollView(.horizontal, showsIndicators: false) {
            HStack(spacing: 8) {
                ForEach(Array(vm.groupNames.enumerated()), id: \.offset) { idx, name in
                    let selected = idx == vm.selectedGroupIndex
                    Button(action: { vm.selectGroup(idx) }) {
                        Text(name)
                            .font(.system(size: 12, weight: .bold))
                            .foregroundColor(selected ? HomeTheme.cyanBright : HomeTheme.textSecondary)
                            .padding(.horizontal, 14)
                            .padding(.vertical, 6)
                            .background(selected ? HomeTheme.cyanBg : HomeTheme.chipInactive)
                            .overlay(Capsule().stroke(selected ? HomeTheme.cyan : HomeTheme.chipBorder, lineWidth: 1))
                            .clipShape(Capsule())
                    }
                    .buttonStyle(.plain)
                }
            }
            .padding(.horizontal, 16)
            .padding(.bottom, 6)
        }
    }

    private func deviceCard(_ item: NexusDeviceItem) -> some View {
        let reachable = item.isOnline || item.isLocal
        return Button(action: { onSelectDevice(item.device) }) {
            VStack(alignment: .leading, spacing: 10) {
                HStack {
                    ZStack {
                        Circle()
                            .fill(item.isPowerOn ? HomeTheme.cyanBg : HomeTheme.chipInactive)
                            .frame(width: 40, height: 40)
                        Image(systemName: item.isPowerOn ? "lightbulb.fill" : "lightbulb")
                            .font(.system(size: 18, weight: .semibold))
                            .foregroundColor(item.isPowerOn ? HomeTheme.cyanBright : HomeTheme.textSecondary)
                    }

                    Spacer()

                    if item.powerParamName != nil {
                        Button(action: {
                            UIImpactFeedbackGenerator(style: .light).impactOccurred()
                            vm.toggleDevice(item)
                        }) {
                            Image(systemName: "power")
                                .font(.system(size: 13, weight: .bold))
                                .foregroundColor(item.isPowerOn ? HomeTheme.onCyan : HomeTheme.textSecondary)
                                .frame(width: 32, height: 32)
                                .background(item.isPowerOn ? HomeTheme.cyan : HomeTheme.chipInactive)
                                .overlay(Circle().stroke(item.isPowerOn ? Color.clear : HomeTheme.chipBorder, lineWidth: 1))
                                .clipShape(Circle())
                        }
                        .buttonStyle(.plain)
                    }
                }

                VStack(alignment: .leading, spacing: 4) {
                    Text(item.displayName)
                        .font(.system(size: 14, weight: .bold))
                        .foregroundColor(HomeTheme.textPrimary)
                        .lineLimit(2)

                    if let mode = item.aquariumMode, let b = item.brightness {
                        Text("\(mode) • \(b)%")
                            .font(.system(size: 11, design: .monospaced))
                            .foregroundColor(item.isPowerOn ? HomeTheme.cyan : HomeTheme.textSecondary)
                            .lineLimit(1)
                    } else if let b = item.brightness {
                        Text(item.isPowerOn ? "Đang bật • \(b)%" : "Đã tắt")
                            .font(.system(size: 11, design: .monospaced))
                            .foregroundColor(item.isPowerOn ? HomeTheme.cyan : HomeTheme.textSecondary)
                    } else {
                        Text(item.isPowerOn ? "Đang bật" : "Đã tắt")
                            .font(.system(size: 11, design: .monospaced))
                            .foregroundColor(item.isPowerOn ? HomeTheme.cyan : HomeTheme.textSecondary)
                    }

                    HStack(spacing: 4) {
                        Circle()
                            .fill(reachable ? HomeTheme.emerald : HomeTheme.alertRed)
                            .frame(width: 6, height: 6)
                        Text(item.isLocal ? "LAN" : (item.isOnline ? "Trực tuyến" : "Ngoại tuyến"))
                            .font(.system(size: 10, weight: .semibold))
                            .foregroundColor(reachable ? HomeTheme.emerald : HomeTheme.alertRed)
                    }
                    .padding(.top, 2)
                }
            }
            .padding(14)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(HomeTheme.cardBg)
            .cornerRadius(18)
            .overlay(
                RoundedRectangle(cornerRadius: 18)
                    .stroke(item.isPowerOn ? HomeTheme.cyan.opacity(0.65) : HomeTheme.cardBorder, lineWidth: item.isPowerOn ? 1.2 : 1)
            )
        }
        .buttonStyle(.plain)
    }

    private var emptyStateCard: some View {
        VStack(spacing: 14) {
            Image("brand_icon")
                .resizable()
                .scaledToFit()
                .frame(width: 72, height: 72)
                .clipShape(RoundedRectangle(cornerRadius: 18))
                .overlay(RoundedRectangle(cornerRadius: 18).stroke(HomeTheme.cardBorder, lineWidth: 1))

            Text("Chưa có thiết bị nào")
                .font(.system(size: 17, weight: .bold))
                .foregroundColor(HomeTheme.textPrimary)

            Text("Nhấn nút bên dưới để quét mã QR hoặc ghép nối đèn hồ cá ESP32-C3 qua Bluetooth / Wi-Fi.")
                .font(.system(size: 13))
                .foregroundColor(HomeTheme.textSecondary)
                .multilineTextAlignment(.center)

            Button(action: onAddDevice) {
                Text("+ Thêm thiết bị ngay")
                    .font(.system(size: 14, weight: .bold))
                    .foregroundColor(HomeTheme.onCyan)
                    .padding(.horizontal, 22)
                    .padding(.vertical, 12)
                    .background(HomeTheme.cyan)
                    .clipShape(Capsule())
            }
            .buttonStyle(.plain)
            .padding(.top, 4)
        }
        .padding(24)
        .frame(maxWidth: .infinity)
        .background(HomeTheme.cardBg)
        .cornerRadius(20)
        .overlay(RoundedRectangle(cornerRadius: 20).stroke(HomeTheme.cardBorder, lineWidth: 1))
    }
}
