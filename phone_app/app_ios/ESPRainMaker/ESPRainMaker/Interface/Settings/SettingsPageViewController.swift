// Copyright 2020 Espressif Systems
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
//  SettingsPageViewController.swift
//  ESPRainMaker
//

import Foundation
import JWTDecode
import SwiftUI
import UIKit

// MARK: - Nexus Settings ViewModel

private final class NexusSettingsViewModel: ObservableObject {
    @Published var email: String = ""
    @Published var pendingCount: Int = 0
    @Published var isDarkMode: Bool = UserDefaults.standard.object(forKey: "nexus_dark_mode") as? Bool ?? true
}

// MARK: - SwiftUI Settings Screen (1:1 Android Dark/Light Nexus Profile UI)

private struct NexusSettingsView: View {
    @ObservedObject var vm: NexusSettingsViewModel
    @Environment(\.colorScheme) private var colorScheme

    let onToggleDarkMode: (Bool) -> Void
    let onAccount: () -> Void
    let onNotifications: () -> Void
    let onVoiceServices: () -> Void
    let onAbout: () -> Void
    let onLogout: () -> Void

    private var isDark: Bool { colorScheme == .dark }
    private var bg: Color { isDark ? Color(red: 11/255, green: 16/255, blue: 27/255) : Color(red: 243/255, green: 246/255, blue: 250/255) }
    private var cardBg: Color { isDark ? Color(red: 21/255, green: 29/255, blue: 46/255) : .white }
    private var cardBorder: Color { isDark ? Color(red: 36/255, green: 51/255, blue: 76/255) : Color(red: 226/255, green: 232/255, blue: 240/255) }
    private var dividerColor: Color { isDark ? Color(red: 36/255, green: 51/255, blue: 76/255).opacity(0.75) : Color(red: 241/255, green: 245/255, blue: 249/255) }
    private var textPrimary: Color { isDark ? Color(red: 241/255, green: 245/255, blue: 249/255) : Color(red: 15/255, green: 23/255, blue: 42/255) }
    private var textSecondary: Color { isDark ? Color(red: 148/255, green: 163/255, blue: 184/255) : Color(red: 100/255, green: 116/255, blue: 139/255) }
    private var accent: Color { isDark ? Color(red: 0/255, green: 229/255, blue: 255/255) : Color(red: 0/255, green: 104/255, blue: 122/255) }
    private var accentBg: Color { isDark ? Color(red: 16/255, green: 54/255, blue: 71/255) : Color(red: 204/255, green: 251/255, blue: 241/255) }
    private var dangerRed: Color { isDark ? Color(red: 255/255, green: 107/255, blue: 127/255) : Color(red: 220/255, green: 38/255, blue: 38/255) }

    var body: some View {
        ZStack {
            bg.ignoresSafeArea()

            ScrollView(showsIndicators: false) {
                VStack(alignment: .leading, spacing: 14) {
                    // Header
                    Text("Cài đặt")
                        .font(.system(size: 24, weight: .bold))
                        .foregroundColor(textPrimary)
                        .padding(.top, 8)
                        .padding(.bottom, 2)

                    // 1. User Info Card
                    HStack(spacing: 14) {
                        ZStack {
                            Circle()
                                .fill(accentBg)
                                .frame(width: 52, height: 52)
                            Image(systemName: "person.fill")
                                .font(.system(size: 24, weight: .semibold))
                                .foregroundColor(accent)
                        }

                        VStack(alignment: .leading, spacing: 4) {
                            Text("EMAIL TÀI KHOẢN")
                                .font(.system(size: 10, weight: .bold, design: .monospaced))
                                .foregroundColor(accent)
                            Text(vm.email.isEmpty ? "Chưa đăng nhập" : vm.email)
                                .font(.system(size: 16, weight: .semibold))
                                .foregroundColor(textPrimary)
                                .lineLimit(1)
                                .truncationMode(.middle)
                        }
                        Spacer()
                    }
                    .padding(16)
                    .background(cardBg)
                    .cornerRadius(16)
                    .overlay(RoundedRectangle(cornerRadius: 16).stroke(cardBorder, lineWidth: 1))

                    // 2. Dark / Light Mode Toggle Card
                    HStack(spacing: 12) {
                        ZStack {
                            RoundedRectangle(cornerRadius: 10)
                                .fill(accentBg)
                                .frame(width: 36, height: 36)
                            Image(systemName: vm.isDarkMode ? "moon.fill" : "sun.max.fill")
                                .font(.system(size: 16, weight: .semibold))
                                .foregroundColor(accent)
                        }

                        VStack(alignment: .leading, spacing: 2) {
                            Text("Chế độ Tối (Dark Mode)")
                                .font(.system(size: 15, weight: .semibold))
                                .foregroundColor(textPrimary)
                            Text(vm.isDarkMode
                                 ? "Đang dùng giao diện Tối • Chạm để đổi Sáng / Tối"
                                 : "Đang dùng giao diện Sáng • Chạm để đổi Sáng / Tối")
                                .font(.system(size: 11))
                                .foregroundColor(textSecondary)
                        }

                        Spacer()

                        Toggle("", isOn: Binding(
                            get: { vm.isDarkMode },
                            set: { newVal in
                                vm.isDarkMode = newVal
                                onToggleDarkMode(newVal)
                            }
                        ))
                        .labelsHidden()
                        .tint(accent)
                    }
                    .padding(14)
                    .background(cardBg)
                    .cornerRadius(16)
                    .overlay(RoundedRectangle(cornerRadius: 16).stroke(cardBorder, lineWidth: 1))

                    // 3. Settings Menu Card (Full-Opacity Crisp Rows)
                    VStack(spacing: 0) {
                        settingsRow(icon: "person.text.rectangle.fill", title: "Tài khoản", badge: 0, action: onAccount)
                        rowDivider
                        settingsRow(icon: "bell.fill", title: "Thông báo", badge: vm.pendingCount, action: onNotifications)
                        rowDivider
                        settingsRow(icon: "mic.fill", title: "Điều khiển giọng nói", badge: 0, action: onVoiceServices)
                        rowDivider
                        settingsRow(icon: "info.circle.fill", title: "Giới thiệu", badge: 0, action: onAbout)
                    }
                    .background(cardBg)
                    .cornerRadius(16)
                    .overlay(RoundedRectangle(cornerRadius: 16).stroke(cardBorder, lineWidth: 1))

                    // 4. Logout Card
                    Button(action: onLogout) {
                        HStack(spacing: 8) {
                            Image(systemName: "rectangle.portrait.and.arrow.right")
                                .font(.system(size: 16, weight: .bold))
                            Text("Đăng xuất")
                                .font(.system(size: 16, weight: .bold))
                        }
                        .foregroundColor(dangerRed)
                        .frame(maxWidth: .infinity)
                        .padding(.vertical, 15)
                        .background(cardBg)
                        .cornerRadius(16)
                        .overlay(RoundedRectangle(cornerRadius: 16).stroke(dangerRed.opacity(0.35), lineWidth: 1))
                    }
                    .buttonStyle(.plain)
                    .padding(.top, 4)

                    // Footer Version
                    Text("Nexus Aquarium Light • v\(Constants.appVersion)")
                        .font(.system(size: 11, design: .monospaced))
                        .foregroundColor(textSecondary)
                        .frame(maxWidth: .infinity, alignment: .center)
                        .padding(.top, 6)
                        .padding(.bottom, 24)
                }
                .padding(.horizontal, 16)
            }
        }
    }

    private var rowDivider: some View {
        Rectangle()
            .fill(dividerColor)
            .frame(height: 1)
            .padding(.leading, 62)
    }

    private func settingsRow(icon: String, title: String, badge: Int, action: @escaping () -> Void) -> some View {
        Button(action: action) {
            HStack(spacing: 12) {
                ZStack {
                    RoundedRectangle(cornerRadius: 10)
                        .fill(accentBg)
                        .frame(width: 34, height: 34)
                    Image(systemName: icon)
                        .font(.system(size: 15, weight: .semibold))
                        .foregroundColor(accent)
                }

                Text(title)
                    .font(.system(size: 15, weight: .semibold))
                    .foregroundColor(textPrimary)

                Spacer()

                if badge > 0 {
                    Text("\(badge)")
                        .font(.system(size: 11, weight: .bold))
                        .foregroundColor(.white)
                        .padding(.horizontal, 8)
                        .padding(.vertical, 3)
                        .background(dangerRed)
                        .clipShape(Capsule())
                }

                Image(systemName: "chevron.right")
                    .font(.system(size: 13, weight: .semibold))
                    .foregroundColor(textSecondary)
            }
            .padding(.horizontal, 14)
            .padding(.vertical, 13)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
    }
}

// MARK: - SettingsPageViewController

class SettingsPageViewController: UIViewController {
    @IBOutlet var emailLabel: UILabel!
    @IBOutlet var privacyView: UIView!
    @IBOutlet var notificationCount: UILabel!
    @IBOutlet var notificationView: UIView!
    @IBOutlet var pendingActionView: UIView!

    private let settingsVM = NexusSettingsViewModel()
    private var settingsHost: UIHostingController<NexusSettingsView>?

    override func viewDidLoad() {
        super.viewDidLoad()

        NotificationCenter.default.addObserver(self, selector: #selector(updateUIView), name: Notification.Name(Constants.uiViewUpdateNotification), object: nil)
        navigationController?.navigationBar.isHidden = true

        if !Configuration.shared.appConfiguration.supportSharing {
            pendingActionView?.isHidden = true
            pendingActionView?.heightAnchor.constraint(equalToConstant: 0.0).isActive = true
        }
        setupNexusSettingsDashboard()
    }

    private func setupNexusSettingsDashboard() {
        let rootView = NexusSettingsView(
            vm: settingsVM,
            onToggleDarkMode: { [weak self] isDark in
                self?.applyDarkMode(isDark)
            },
            onAccount: { [weak self] in
                guard let self = self else { return }
                self.accountButtonPressed(self)
            },
            onNotifications: { [weak self] in
                self?.openNotifications()
            },
            onVoiceServices: { [weak self] in
                self?.openVoiceServices()
            },
            onAbout: { [weak self] in
                self?.openAbout()
            },
            onLogout: { [weak self] in
                guard let self = self else { return }
                self.signOut(self)
            }
        )

        let host = UIHostingController(rootView: rootView)
        addChild(host)
        host.view.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(host.view)
        NSLayoutConstraint.activate([
            host.view.topAnchor.constraint(equalTo: view.topAnchor),
            host.view.bottomAnchor.constraint(equalTo: view.bottomAnchor),
            host.view.leadingAnchor.constraint(equalTo: view.leadingAnchor),
            host.view.trailingAnchor.constraint(equalTo: view.trailingAnchor)
        ])
        host.didMove(toParent: self)
        settingsHost = host
    }

    private func applyDarkMode(_ isDark: Bool) {
        UserDefaults.standard.set(isDark, forKey: "nexus_dark_mode")
        let style: UIUserInterfaceStyle = isDark ? .dark : .light
        view.window?.overrideUserInterfaceStyle = style
        if let scenes = UIApplication.shared.connectedScenes as? Set<UIWindowScene> {
            for scene in scenes {
                for w in scene.windows {
                    w.overrideUserInterfaceStyle = style
                }
            }
        }
    }

    private func openNotifications() {
        let storyboard = UIStoryboard(name: "User", bundle: nil)
        if let vc = storyboard.instantiateViewController(withIdentifier: "notificationsVC") as? NotificationsViewController {
            navigationController?.pushViewController(vc, animated: true)
        }
    }

    private func openVoiceServices() {
        let storyboard = UIStoryboard(name: "User", bundle: nil)
        if let vc = storyboard.instantiateViewController(withIdentifier: "VoiceServicesViewController") as? VoiceServicesViewController {
            navigationController?.pushViewController(vc, animated: true)
        }
    }

    private func openAbout() {
        let storyboard = UIStoryboard(name: "User", bundle: nil)
        if let vc = storyboard.instantiateViewController(withIdentifier: "aboutVC") as? AboutViewController {
            navigationController?.pushViewController(vc, animated: true)
        }
    }

    @objc func updateUIView() {
        for subview in view.subviews {
            subview.setNeedsDisplay()
        }
    }

    override func viewWillAppear(_ animated: Bool) {
        super.viewWillAppear(animated)

        tabBarController?.tabBar.isHidden = false
        let email = User.shared.userInfo.email
        emailLabel?.text = email
        settingsVM.email = email
        settingsVM.isDarkMode = UserDefaults.standard.object(forKey: "nexus_dark_mode") as? Bool ?? true

        if Configuration.shared.appConfiguration.supportSharing {
            var pendingRequestCount = 0
            for request in NodeSharingManager.shared.sharingRequestsReceived {
                if request.request_status?.lowercased() == "pending" {
                    pendingRequestCount += 1
                }
            }
            settingsVM.pendingCount = pendingRequestCount
            if pendingRequestCount > 0 {
                notificationCount?.text = "\(pendingRequestCount)"
                notificationView?.isHidden = false
            } else {
                notificationCount?.text = ""
                notificationView?.isHidden = true
            }
            getSharingRequests()
        }
    }

    @IBAction func signOut(_: Any) {
        let alertController = UIAlertController(title: "Đăng xuất", message: "Bạn có chắc chắn muốn đăng xuất khỏi tài khoản này?", preferredStyle: .alert)
        let cancelAction = UIAlertAction(title: "Hủy", style: .cancel, handler: nil)
        let confirmAction = UIAlertAction(title: "Đăng xuất", style: .destructive) { _ in
            DispatchQueue.main.async {
                Utility.showLoader(message: "Đang đăng xuất...", view: self.view)
            }
            let service = ESPLogoutService(presenter: self)
            service.logoutUser()
        }
        alertController.addAction(cancelAction)
        alertController.addAction(confirmAction)
        present(alertController, animated: true, completion: nil)
    }

    @IBAction func backButtonPressed(_: Any) {
        navigationController?.popViewController(animated: true)
    }

    @IBAction func accountButtonPressed(_: Any) {
        let storyboard = UIStoryboard(name: "UserAccount", bundle: nil)
        let userAccountVC = storyboard.instantiateViewController(withIdentifier: "userAccountVC") as! UserAccountViewController
        navigationController?.pushViewController(userAccountVC, animated: true)
    }

    func imageWith(name: String?) -> UIImage? {
        let frame = CGRect(x: 0, y: 0, width: 100, height: 100)
        let nameLabel = UILabel(frame: frame)
        nameLabel.textAlignment = .center
        nameLabel.backgroundColor = .white
        nameLabel.textColor = .lightGray
        nameLabel.font = UIFont.boldSystemFont(ofSize: 40)
        nameLabel.text = name
        UIGraphicsBeginImageContext(frame.size)
        if let currentContext = UIGraphicsGetCurrentContext() {
            nameLabel.layer.render(in: currentContext)
            let nameImage = UIGraphicsGetImageFromCurrentImageContext()
            return nameImage
        }
        return nil
    }

    private func getSharingRequests() {
        NodeSharingManager.shared.getSharingRequests(primaryUser: false) { requests, error in
            guard let _ = error else {
                DispatchQueue.main.async {
                    var count = 0
                    if let sharingRequests = requests {
                        for request in sharingRequests {
                            if request.request_status?.lowercased() == "pending" {
                                count += 1
                            }
                        }
                    }
                    self.settingsVM.pendingCount = count
                    if count > 0 {
                        self.notificationCount?.text = "\(count)"
                        self.notificationView?.isHidden = false
                    } else {
                        self.notificationCount?.text = ""
                        self.notificationView?.isHidden = true
                    }
                }
                return
            }
        }
    }
}

extension SettingsPageViewController: ESPLogoutUserPresentationLogic, ESPNoRefreshTokenLogic {

    func userLoggedOut(withError error: ESPAPIError?) {
        self.clearUserData()
        DispatchQueue.main.async {
            Utility.hideLoader(view: self.view)
            self.tabBarController?.selectedIndex = 0
            let storyboard = UIStoryboard(name: "Login", bundle: nil)
            if let nav = storyboard.instantiateViewController(withIdentifier: "signInController") as? UINavigationController {
                if let _ = nav.viewControllers.first as? SignInViewController, let tab = self.tabBarController {
                    nav.modalPresentationStyle = .fullScreen
                    tab.present(nav, animated: true, completion: nil)
                }
            }
        }
    }
}
