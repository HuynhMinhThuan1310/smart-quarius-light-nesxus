// Copyright 2021 Espressif Systems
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
//  ESPIdProviderLoginService.swift
//  ESPRainMaker
//

import Foundation
import Alamofire
import AuthenticationServices
import SafariServices

protocol ESPIdProviderLoginLogic {
    func loginWith(idProvider: String)
    func requestToken(code: String)
}

class ESPIdProviderLoginService: ESPIdProviderLoginLogic {
    
    var authURL: String
    var redirectURL: String
    var appClientID: String?
    var apiWorker: ESPAPIWorker
    var apiParser: ESPAPIParser
    var presenter: ESPIdProviderLoginPresenter?
    weak var presentationContextProvider: ASWebAuthenticationPresentationContextProviding?
    
    var webAuthSession: ASWebAuthenticationSession?
    
    convenience init(presenter: ESPIdProviderLoginPresenter?, presentationContextProvider: ASWebAuthenticationPresentationContextProviding? = nil) {
        self.init(authURL: ESPURLParams.shared.authURL,
                  redirectURL: ESPURLParams.shared.redirectURL,
                  appClientID: ESPURLParams.shared.appClientID,
                  apiWorker: ESPAPIWorker(),
                  apiParser: ESPAPIParser(),
                  presenter: presenter,
                  presentationContextProvider: presentationContextProvider)
    }
    
    private init(authURL: String,
                 redirectURL: String,
                 appClientID: String?,
                 apiWorker: ESPAPIWorker,
                 apiParser: ESPAPIParser,
                 presenter: ESPIdProviderLoginPresenter?,
                 presentationContextProvider: ASWebAuthenticationPresentationContextProviding? = nil) {
        self.authURL = authURL
        self.redirectURL = redirectURL
        self.appClientID = appClientID
        self.apiWorker = apiWorker
        self.apiParser = apiParser
        self.presenter = presenter
        self.presentationContextProvider = presentationContextProvider
    }
    
    
    /// Login with third party login (modern ASWebAuthenticationSession for iOS 13+)
    /// - Parameter idProvider: third party login provider
    func loginWith(idProvider: String) {
        let encodedRedirect = self.redirectURL.addingPercentEncoding(withAllowedCharacters: .urlQueryAllowed) ?? self.redirectURL
        var urlString = self.authURL + "/authorize?identity_provider=" + idProvider + "&redirect_uri=" + encodedRedirect + "&response_type=CODE&client_id="
        if let clientId = self.appClientID {
            urlString += clientId
        }
        guard let authEndpointURL = URL(string: urlString) else {
            DispatchQueue.main.async { self.presenter?.loginFailed() }
            return
        }
        // ASWebAuthenticationSession requires ONLY the scheme (e.g. "com.espressif.rainmaker.softap")
        let callbackScheme = URL(string: self.redirectURL)?.scheme ?? self.redirectURL.components(separatedBy: "://").first ?? self.redirectURL

        let authSession = ASWebAuthenticationSession(url: authEndpointURL, callbackURLScheme: callbackScheme) { [weak self] callbackURL, error in
            guard let self = self else { return }
            self.webAuthSession = nil
            if let error = error {
                let nsErr = error as NSError
                // User cancelled browser sheet — do not show error alert
                if nsErr.domain == ASWebAuthenticationSessionErrorDomain && nsErr.code == ASWebAuthenticationSessionError.canceledLogin.rawValue {
                    return
                }
                DispatchQueue.main.async { self.presenter?.loginFailed() }
                return
            }
            if let code = self.apiParser.parseRequestToken(url: callbackURL) {
                self.requestToken(code: code)
                return
            }
            DispatchQueue.main.async { self.presenter?.loginFailed() }
        }
        if #available(iOS 13.0, *) {
            authSession.presentationContextProvider = self.presentationContextProvider
            authSession.prefersEphemeralWebBrowserSession = false
        }
        self.webAuthSession = authSession
        DispatchQueue.main.async {
            authSession.start()
        }
    }
    
    /// Request access token
    /// - Parameter code: code to retrieve access token
    func requestToken(code: String) {
        apiWorker.callAPI(endPoint: .requestToken(authURL: self.authURL, redirectURL: self.redirectURL, code: code, appClientId: self.appClientID), encoding: URLEncoding.default) { [weak self] data, error in
            guard let self = self else { return }
            if error == nil, let jsonData = data {
                let decoder = JSONDecoder()
                if let requestToken = try? decoder.decode(RequestToken.self, from: jsonData), requestToken.accessToken != nil {
                    DispatchQueue.main.async {
                        self.presenter?.loginSuccess(requestToken: requestToken)
                    }
                    return
                }
            }
            DispatchQueue.main.async {
                self.presenter?.loginFailed()
            }
        }
    }
}

struct RequestToken: Codable {
    
    var idToken: String?
    var accessToken: String?
    var refreshToken: String?
    var expiresIn: Int?
    var tokenType: String?
    
    enum CodingKeys: String, CodingKey {
        case idToken = "id_token"
        case accessToken = "access_token"
        case refreshToken = "refresh_token"
        case expiresIn = "expires_in"
        case tokenType = "token_type"
    }
}


