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
import UIKit

class SettingsPageViewController: UIViewController {
    @IBOutlet var emailLabel: UILabel!
    @IBOutlet var privacyView: UIView!
    @IBOutlet var notificationCount: UILabel!
    @IBOutlet var notificationView: UIView!
    @IBOutlet var pendingActionView: UIView!

    override func viewDidLoad() {
        super.viewDidLoad()

        NotificationCenter.default.addObserver(self, selector: #selector(updateUIView), name: Notification.Name(Constants.uiViewUpdateNotification), object: nil)
        navigationController?.navigationBar.isHidden = true

        if !Configuration.shared.appConfiguration.supportSharing {
            pendingActionView.isHidden = true
            pendingActionView.heightAnchor.constraint(equalToConstant: 0.0).isActive = true
        }
        applyNexusProfileStyling()
        setupThemeToggleBar()
    }

    private func applyNexusProfileStyling() {
        let bg = UIColor { trait in
            trait.userInterfaceStyle == .dark ? UIColor(hexString: "#0B101B") : UIColor(hexString: "#F3F6FA")
        }
        let cardBg = UIColor { trait in
            trait.userInterfaceStyle == .dark ? UIColor(hexString: "#151D2E") : UIColor.white
        }
        let textPrimary = UIColor { trait in
            trait.userInterfaceStyle == .dark ? UIColor(hexString: "#F1F5F9") : UIColor(hexString: "#0F172A")
        }
        let textMuted = UIColor { trait in
            trait.userInterfaceStyle == .dark ? UIColor(hexString: "#94A3B8") : UIColor(hexString: "#64748B")
        }
        let dangerRed = UIColor { trait in
            trait.userInterfaceStyle == .dark ? UIColor(hexString: "#FF6B7F") : UIColor(hexString: "#DC2626")
        }

        view.backgroundColor = bg
        emailLabel?.textColor = textPrimary
        emailLabel?.font = UIFont.systemFont(ofSize: 15, weight: .semibold)

        let translations: [String: String] = [
            "user profile": "Hồ sơ cá nhân",
            "account": "Tài khoản",
            "notifications": "Thông báo",
            "voice services": "Điều khiển giọng nói",
            "about": "Giới thiệu",
            "logout": "Đăng xuất",
            "sharing requests": "Yêu cầu chia sẻ",
            "pending requests": "Yêu cầu đang chờ"
        ]

        func styleTree(_ root: UIView) {
            for sub in root.subviews {
                if sub.tag == 9950 { continue }
                if let lbl = sub as? UILabel {
                    let raw = (lbl.text ?? "").trimmingCharacters(in: .whitespacesAndNewlines)
                    let key = raw.lowercased()
                    if let vi = translations[key] {
                        lbl.text = vi
                    }
                    if key == "logout" || lbl.text == "Đăng xuất" {
                        lbl.textColor = dangerRed
                        lbl.font = UIFont.systemFont(ofSize: 15, weight: .bold)
                    } else if key == "user profile" || lbl.text == "Hồ sơ cá nhân" {
                        lbl.textColor = textPrimary
                        lbl.font = UIFont.systemFont(ofSize: 18, weight: .bold)
                    } else if lbl == emailLabel {
                        lbl.textColor = textPrimary
                    } else if lbl == notificationCount {
                        lbl.textColor = .white
                    } else {
                        lbl.textColor = (lbl.font.pointSize <= 13) ? textMuted : textPrimary
                    }
                } else if let btn = sub as? UIButton {
                    let raw = (btn.title(for: .normal) ?? "").trimmingCharacters(in: .whitespacesAndNewlines)
                    let key = raw.lowercased()
                    if let vi = translations[key] {
                        btn.setTitle(vi, for: .normal)
                    }
                    if key == "logout" || btn.title(for: .normal) == "Đăng xuất" {
                        btn.setTitleColor(dangerRed, for: .normal)
                        btn.titleLabel?.font = UIFont.systemFont(ofSize: 15, weight: .bold)
                    }
                } else if !(sub is UIImageView) && !(sub is UISwitch) {
                    if let bgCol = sub.backgroundColor, bgCol != .clear {
                        sub.backgroundColor = cardBg
                    }
                }
                styleTree(sub)
            }
        }
        styleTree(view)
    }

    private func setupThemeToggleBar() {
        guard view.viewWithTag(9950) == nil else { return }
        let bar = UIView()
        bar.tag = 9950
        bar.backgroundColor = UIColor { trait in
            trait.userInterfaceStyle == .dark ? UIColor(hexString: "#151D2E") : UIColor.white
        }
        bar.layer.cornerRadius = 14
        bar.layer.borderWidth = 1
        bar.layer.borderColor = UIColor(hexString: "#24334C").withAlphaComponent(0.35).cgColor
        bar.translatesAutoresizingMaskIntoConstraints = false

        let title = UILabel()
        title.text = "🌙 Chế độ Tối (Dark Mode)"
        title.font = UIFont.systemFont(ofSize: 15, weight: .semibold)
        title.textColor = UIColor { trait in
            trait.userInterfaceStyle == .dark ? UIColor(hexString: "#F1F5F9") : UIColor(hexString: "#0F172A")
        }
        title.translatesAutoresizingMaskIntoConstraints = false

        let toggle = UISwitch()
        toggle.onTintColor = UIColor(hexString: "#0284C7")
        let isDark = UserDefaults.standard.object(forKey: "nexus_dark_mode") as? Bool ?? true
        toggle.isOn = isDark
        toggle.addTarget(self, action: #selector(darkModeSwitchChanged(_:)), for: .valueChanged)
        toggle.translatesAutoresizingMaskIntoConstraints = false

        bar.addSubview(title)
        bar.addSubview(toggle)
        view.addSubview(bar)

        NSLayoutConstraint.activate([
            bar.leadingAnchor.constraint(equalTo: view.safeAreaLayoutGuide.leadingAnchor, constant: 16),
            bar.trailingAnchor.constraint(equalTo: view.safeAreaLayoutGuide.trailingAnchor, constant: -16),
            bar.bottomAnchor.constraint(equalTo: view.safeAreaLayoutGuide.bottomAnchor, constant: -12),
            bar.heightAnchor.constraint(equalToConstant: 52),
            title.leadingAnchor.constraint(equalTo: bar.leadingAnchor, constant: 16),
            title.centerYAnchor.constraint(equalTo: bar.centerYAnchor),
            toggle.trailingAnchor.constraint(equalTo: bar.trailingAnchor, constant: -14),
            toggle.centerYAnchor.constraint(equalTo: bar.centerYAnchor)
        ])
    }

    @objc private func darkModeSwitchChanged(_ sender: UISwitch) {
        let isDark = sender.isOn
        UserDefaults.standard.set(isDark, forKey: "nexus_dark_mode")
        if #available(iOS 13.0, *) {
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
    }

    override func viewDidLayoutSubviews() {
        super.viewDidLayoutSubviews()
    }

    @objc func updateUIView() {
        for subview in view.subviews {
            subview.setNeedsDisplay()
            for item in subview.subviews {
                item.setNeedsDisplay()
            }
        }
    }

    override func viewWillAppear(_ animated: Bool) {
        super.viewWillAppear(animated)

        tabBarController?.tabBar.isHidden = false
        emailLabel.text = User.shared.userInfo.email

        if Configuration.shared.appConfiguration.supportSharing {
            var pendingRequestCount = 0
            // Update badge for pending notifications.
            for request in NodeSharingManager.shared.sharingRequestsReceived {
                if request.request_status?.lowercased() == "pending" {
                    pendingRequestCount += 1
                }
            }
            if pendingRequestCount > 0 {
                notificationCount.text = "\(pendingRequestCount)"
                notificationView.isHidden = false
            } else {
                notificationCount.text = ""
                notificationView.isHidden = true
            }
            getSharingRequests()
        }
    }

    @IBAction func signOut(_: Any) {
        let alertController = UIAlertController(title: "Logout", message: "Do you like to proceed?", preferredStyle: .alert)
        let cancelAction = UIAlertAction(title: "Cancel", style: .default, handler: nil)
        let confirmAction = UIAlertAction(title: "Confirm", style: .destructive) { _ in
            DispatchQueue.main.async {
                Utility.showLoader(message: "Logging Out", view: self.view)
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
                    if count > 0 {
                        self.notificationCount.text = "\(count)"
                        self.notificationView.isHidden = false
                    } else {
                        self.notificationCount.text = ""
                        self.notificationView.isHidden = true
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
