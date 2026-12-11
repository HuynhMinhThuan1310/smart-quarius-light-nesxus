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
            let isDark = UserDefaults.standard.object(forKey: "nexus_dark_mode") as? Bool ?? true
            newWindow.overrideUserInterfaceStyle = isDark ? .dark : .light
            let storyboard = UIStoryboard(name: "Main", bundle: nil)
            newWindow.rootViewController = storyboard.instantiateInitialViewController()
            window = newWindow
            newWindow.makeKeyAndVisible()
        }
        if let appDelegate = UIApplication.shared.delegate as? AppDelegate {
            appDelegate.window = window
        }
    }

    func scene(_ scene: UIScene, continue userActivity: NSUserActivity) {
        if let appDelegate = UIApplication.shared.delegate as? AppDelegate {
            _ = appDelegate.application(UIApplication.shared, continue: userActivity, restorationHandler: { _ in })
        }
    }

    func sceneDidBecomeActive(_ scene: UIScene) {
        if let appDelegate = UIApplication.shared.delegate as? AppDelegate {
            appDelegate.window = window
        }
    }
}
