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
//  SceneDelegate.swift
//  ESPRainMaker
//

import UIKit

class SceneDelegate: UIResponder, UIWindowSceneDelegate {
    var window: UIWindow?

    func scene(_ scene: UIScene, willConnectTo session: UISceneSession, options connectionOptions: UIScene.ConnectionOptions) {
        guard let windowScene = scene as? UIWindowScene else { return }
        if window == nil {
            let newWindow = UIWindow(windowScene: windowScene)
            let storyboard = UIStoryboard(name: "Main", bundle: nil)
            newWindow.rootViewController = storyboard.instantiateInitialViewController()
            window = newWindow
            newWindow.makeKeyAndVisible()
        }
        applySavedAppearance()
        if let tabVC = window?.rootViewController as? UITabBarController {
            configureNexusTabBar(tabVC)
        }
        if let appDelegate = UIApplication.shared.delegate as? AppDelegate {
            appDelegate.window = window
        }
    }

    private func applySavedAppearance() {
        let isDark = UserDefaults.standard.object(forKey: "nexus_dark_mode") as? Bool ?? true
        window?.overrideUserInterfaceStyle = isDark ? .dark : .light
    }

    /// Replace oversized legacy RainMaker tab PNGs with crisp SF Symbols & Vietnamese titles synced with Android (2 tabs: Thiết bị & Cài đặt)
    private func configureNexusTabBar(_ tabBarController: UITabBarController) {
        let cfg = UIImage.SymbolConfiguration(pointSize: 19, weight: .medium)
        let activeCfg = UIImage.SymbolConfiguration(pointSize: 19, weight: .semibold)
        let specs: [(title: String, icon: String, selectedIcon: String)] = [
            ("Thiết bị", "house", "house.fill"),
            ("Lịch trình", "clock", "clock.fill"),
            ("Ngữ cảnh", "sparkles", "sparkles"),
            ("Cài đặt", "gearshape", "gearshape.fill")
        ]
        guard let vcs = tabBarController.viewControllers else { return }
        for (idx, vc) in vcs.enumerated() where idx < specs.count {
            let spec = specs[idx]
            vc.tabBarItem = UITabBarItem(
                title: spec.title,
                image: UIImage(systemName: spec.icon, withConfiguration: cfg),
                selectedImage: UIImage(systemName: spec.selectedIcon, withConfiguration: activeCfg)
            )
            vc.tabBarItem.tag = idx
        }
    }

    func scene(_ scene: UIScene, continue userActivity: NSUserActivity) {
        if let appDelegate = UIApplication.shared.delegate as? AppDelegate {
            _ = appDelegate.application(UIApplication.shared, continue: userActivity, restorationHandler: { _ in })
        }
    }

    func sceneDidBecomeActive(_ scene: UIScene) {
        applySavedAppearance()
        if let appDelegate = UIApplication.shared.delegate as? AppDelegate {
            appDelegate.window = window
        }
    }
}
