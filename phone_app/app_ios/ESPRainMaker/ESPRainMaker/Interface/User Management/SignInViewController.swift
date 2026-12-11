//
// Copyright 2014-2018 Amazon.com,
// Inc. or its affiliates. All Rights Reserved.
//
// Licensed under the Amazon Software License (the "License").
// You may not use this file except in compliance with the
// License. A copy of the License is located at
//
//     http://aws.amazon.com/asl/
//
// or in the "license" file accompanying this file. This file is
// distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
// CONDITIONS OF ANY KIND, express or implied. See the License
// for the specific language governing permissions and
// limitations under the License.
//

import Alamofire
import AuthenticationServices
import Foundation
import JWTDecode
import SafariServices

class SignInViewController: UIViewController, ESPNoRefreshTokenLogic, UITextViewDelegate {
    
    @IBOutlet var checkBox: UIButton!
    @IBOutlet var signInTopSpace: NSLayoutConstraint!
    @IBOutlet var signUpTopView: NSLayoutConstraint!
    @IBOutlet var signInButton: PrimaryButton!
    @IBOutlet var username: UITextField!
    @IBOutlet var signUpButton: PrimaryButton!
    @IBOutlet var password: UITextField!
    @IBOutlet var topView: UIView!
    @IBOutlet var signUpView: UIView!
    @IBOutlet var signInView: UIView!
    @IBOutlet var segmentControl: UISegmentedControl!
    @IBOutlet var githubLoginButton: UIButton!
    @IBOutlet var googleLoginButton: UIButton!
    @IBOutlet var appleLoginButton: UIButton!
    @IBOutlet var appVersionLabel: UILabel!
    @IBOutlet var signupTextView: UITextView!
    @IBOutlet weak var agreementTextView: UITextView!
    @IBOutlet weak var agreementView: UIView!
    @IBOutlet weak var agreementBox: UIButton!
    var sentTo: String?

    @IBOutlet var registerPassword: UITextField!
    @IBOutlet var confirmPassword: UITextField!
    @IBOutlet var email: UITextField!

    var usernameText: String?
    var session: SFAuthenticationSession!
    private var idProviderService: ESPIdProviderLoginService?
    private var loginService: ESPLoginService?
    var checked = false
    var agreementChecked = false
    
    // String constants
    let privacyLink = "privacy"
    let termsOfUseLink = "termsOfUse"
    let appDelegate = UIApplication.shared.delegate as? AppDelegate

    override func viewWillAppear(_ animated: Bool) {
        super.viewWillAppear(animated)
        navigationController?.presentationController?.delegate = self
        navigationController?.setNavigationBarHidden(true, animated: animated)
        segmentControl.selectedSegmentIndex = 0
        changeSegment()
        password.text = ""
        username.text = ""
        registerPassword.text = ""
        confirmPassword.text = ""
        email.text = ""
        checked = false
        checkBox.setImage(UIImage(named: "checkbox_unchecked"), for: .normal)

        styleOAuthButton(githubLoginButton, title: "Tiếp tục với GitHub", tintIconWhite: true)
        styleOAuthButton(googleLoginButton, title: "Tiếp tục với Google", tintIconWhite: false)
        styleOAuthButton(appleLoginButton, title: "Tiếp tục với Apple", tintIconWhite: true)

        NotificationCenter.default.addObserver(self, selector: #selector(keyboardWillShow), name: UIResponder.keyboardWillShowNotification, object: nil)
        NotificationCenter.default.addObserver(self, selector: #selector(keyboardWillHide), name: UIResponder.keyboardWillHideNotification, object: nil)

        let accentCyan = UIColor(hexString: "#00E5FF")
        let mutedSlate = UIColor(hexString: "#94A3B8")
        segmentControl?.setTitle("Đăng nhập", forSegmentAt: 0)
        segmentControl?.setTitle("Đăng ký", forSegmentAt: 1)
        segmentControl?.setTitleTextAttributes([NSAttributedString.Key.foregroundColor: mutedSlate], for: .normal)
        segmentControl?.setTitleTextAttributes([NSAttributedString.Key.foregroundColor: accentCyan], for: .selected)
        segmentControl?.changeUnderlineColor(color: accentCyan)
        signInButton?.setTitle("Đăng nhập  →", for: .normal)
        signUpButton?.setTitle("Đăng ký  →", for: .normal)
        signInButton?.setTitleColor(.white, for: .normal)
        signUpButton?.setTitleColor(.white, for: .normal)
        applyPrimaryGradient(to: signInButton)
        applyPrimaryGradient(to: signUpButton)
        agreementView?.isHidden = false
    }

    override func viewDidAppear(_ animated: Bool) {
        super.viewDidAppear(animated)

        if User.shared.automaticLogin {
            User.shared.automaticLogin = false
            password.text = User.shared.password
            username.text = User.shared.username
            signIn(username: User.shared.username, password: User.shared.password)
        }
    }

    override func viewWillDisappear(_ animated: Bool) {
        super.viewWillDisappear(animated)
        NotificationCenter.default.removeObserver(self, name: UIResponder.keyboardWillShowNotification, object: nil)
        NotificationCenter.default.removeObserver(self, name: UIResponder.keyboardWillHideNotification, object: nil)
    }

    override func viewDidLoad() {
        super.viewDidLoad()
        presentationController?.delegate = self
        // Looks for single or multiple taps.
        let tap = UITapGestureRecognizer(target: self, action: #selector(dismissKeyboard))
        view.addGestureRecognizer(tap)

        navigationItem.backBarButtonItem = UIBarButtonItem(title: "", style: .plain, target: nil, action: nil)
        navigationItem.backBarButtonItem?.title = ""
        navigationItem.backBarButtonItem?.tintColor = UIColor(red: 234.0 / 255.0, green: 92.0 / 255.0, blue: 97.0 / 255.0, alpha: 1.0)

        NotificationCenter.default.addObserver(self, selector: #selector(keyboardNotification(notification:)), name: UIResponder.keyboardWillChangeFrameNotification, object: nil)
        if #available(iOS 13.0, *) {
            isModalInPresentation = false
        } else {
            // Fallback on earlier versions
        }
        segmentControl.addUnderlineForSelectedSegment()
        appVersionLabel.text = "App Version - v" + Constants.appVersion + " (\(GIT_SHA_VERSION))"
        agreementTextView.delegate = self
        signupTextView.delegate = self

        let textLight = UIColor(hexString: "#CBD5E1")
        let linkCyan = UIColor(hexString: "#00E5FF")
        let regularText = NSMutableAttributedString(string: "Khi tiếp tục, tôi xác nhận đã đọc và đồng ý với ", attributes: [NSAttributedString.Key.foregroundColor: textLight, NSAttributedString.Key.font: UIFont.systemFont(ofSize: 15)])

        let attributes: [NSAttributedString.Key: Any] = [NSAttributedString.Key.underlineStyle: 1, NSAttributedString.Key.underlineColor: linkCyan, NSAttributedString.Key.foregroundColor: linkCyan, NSAttributedString.Key.font: UIFont.systemFont(ofSize: 15, weight: .semibold)]
        let privacyText = NSMutableAttributedString(string: "Chính sách bảo mật")
        privacyText.addAttributes(attributes, range: NSMakeRange(0, privacyText.length))
        privacyText.addAttributes([NSAttributedString.Key.link: privacyLink], range: NSMakeRange(0, privacyText.length))
        regularText.append(privacyText)
        regularText.append(NSMutableAttributedString(string: " và ", attributes: [NSAttributedString.Key.foregroundColor: textLight, NSAttributedString.Key.font: UIFont.systemFont(ofSize: 15)]))
        let termsOfUseText = NSMutableAttributedString(string: "Điều khoản sử dụng")
        termsOfUseText.addAttributes(attributes, range: NSMakeRange(0, termsOfUseText.length))
        termsOfUseText.addAttributes([NSAttributedString.Key.link: termsOfUseLink], range: NSMakeRange(0, termsOfUseText.length))
        regularText.append(termsOfUseText)
        regularText.append(NSMutableAttributedString(string: " của Nexus Aquarium Light.", attributes: [NSAttributedString.Key.foregroundColor: textLight, NSAttributedString.Key.font: UIFont.systemFont(ofSize: 15)]))

        signupTextView.attributedText = regularText
        agreementTextView.attributedText = regularText
        signupTextView.backgroundColor = .clear
        agreementTextView.backgroundColor = .clear
        signupTextView.linkTextAttributes = [.foregroundColor: linkCyan]
        agreementTextView.linkTextAttributes = [.foregroundColor: linkCyan]

        let darkBg = UIColor(hexString: "#0B101B")
        view.backgroundColor = darkBg
        topView?.backgroundColor = darkBg
        signInView?.backgroundColor = darkBg
        signUpView?.backgroundColor = darkBg
        agreementView?.backgroundColor = darkBg
        appVersionLabel?.textColor = UIColor(hexString: "#64748B")
        addNexusConsentBranding()
        styleNexusLoginHeaderAndInputs()
    }

    private func styleOAuthButton(_ button: UIButton?, title: String, tintIconWhite: Bool) {
        guard let btn = button else { return }
        btn.backgroundColor = UIColor(hexString: "#1B2538")
        btn.layer.backgroundColor = UIColor(hexString: "#1B2538").cgColor
        btn.layer.cornerRadius = 14
        btn.layer.borderWidth = 1
        btn.layer.borderColor = UIColor(hexString: "#26354D").cgColor
        btn.layer.shadowOpacity = 0
        btn.layer.masksToBounds = true
        btn.setTitle(title, for: .normal)
        btn.setTitleColor(UIColor(hexString: "#F1F5F9"), for: .normal)
        btn.titleLabel?.font = UIFont.systemFont(ofSize: 16, weight: .semibold)
        if tintIconWhite, let img = btn.image(for: .normal) {
            btn.setImage(img.withRenderingMode(.alwaysTemplate), for: .normal)
            btn.tintColor = UIColor(hexString: "#F1F5F9")
        }
        btn.imageView?.backgroundColor = .clear
    }

    private func styleDarkTextField(_ tf: UITextField?) {
        guard let tf = tf else { return }
        tf.backgroundColor = UIColor(hexString: "#131B2B")
        tf.layer.cornerRadius = 14
        tf.layer.borderWidth = 1
        tf.layer.borderColor = UIColor(hexString: "#26354D").cgColor
        tf.layer.masksToBounds = true
        tf.textColor = UIColor(hexString: "#F1F5F9")
        tf.tintColor = UIColor(hexString: "#00E5FF")
        if let ph = tf.placeholder {
            tf.attributedPlaceholder = NSAttributedString(
                string: ph,
                attributes: [.foregroundColor: UIColor(hexString: "#94A3B8")]
            )
        }
        let pad = UIView(frame: CGRect(x: 0, y: 0, width: 14, height: 1))
        tf.leftView = pad
        tf.leftViewMode = .always
    }

    private func applyPrimaryGradient(to button: UIButton?) {
        guard let btn = button else { return }
        btn.layer.cornerRadius = 14
        btn.layer.masksToBounds = true
        btn.setTitleColor(.white, for: .normal)
        btn.titleLabel?.font = UIFont.systemFont(ofSize: 17, weight: .bold)
        let gradName = "NexusPrimaryGradient"
        let grad: CAGradientLayer
        if let existing = btn.layer.sublayers?.first(where: { $0.name == gradName }) as? CAGradientLayer {
            grad = existing
        } else {
            grad = CAGradientLayer()
            grad.name = gradName
            grad.colors = [
                UIColor(hexString: "#00F0FF").cgColor,
                UIColor(hexString: "#0EA5E9").cgColor,
                UIColor(hexString: "#3B5BDB").cgColor
            ]
            grad.startPoint = CGPoint(x: 0, y: 0.5)
            grad.endPoint = CGPoint(x: 1, y: 0.5)
            btn.layer.insertSublayer(grad, at: 0)
        }
        grad.frame = btn.bounds
        grad.cornerRadius = 14
    }

    private func allImageViews(in root: UIView) -> [UIImageView] {
        var result: [UIImageView] = []
        for sub in root.subviews {
            if let iv = sub as? UIImageView { result.append(iv) }
            result.append(contentsOf: allImageViews(in: sub))
        }
        return result
    }

    private func styleNexusLoginHeaderAndInputs() {
        let brandBannerImg = UIImage(named: "brand_name_icon")
        let githubImg = UIImage(named: "github_logo")
        let appleImg = UIImage(named: "apple_icon")
        let googleImg = UIImage(named: "google_logo")

        var bannerAnchorView: UIView? = nil

        for iv in allImageViews(in: view) {
            // Skip our own consent logo or custom header logo
            if iv.superview?.tag == 9902 || iv.tag == 9903 { continue }
            guard let img = iv.image else { continue }
            if let b = brandBannerImg, img.pngData() == b.pngData() {
                iv.isHidden = true
                bannerAnchorView = iv
            } else if let g = githubImg, img.pngData() == g.pngData() {
                iv.image = img.withRenderingMode(.alwaysTemplate)
                iv.tintColor = UIColor(hexString: "#F1F5F9")
                iv.backgroundColor = .clear
            } else if let a = appleImg, img.pngData() == a.pngData() {
                if #available(iOS 13.0, *) {
                    let cfg = UIImage.SymbolConfiguration(pointSize: 22, weight: .semibold)
                    iv.image = UIImage(systemName: "applelogo", withConfiguration: cfg)?.withRenderingMode(.alwaysTemplate)
                } else {
                    iv.image = img.withRenderingMode(.alwaysTemplate)
                }
                iv.tintColor = UIColor(hexString: "#F1F5F9")
                iv.backgroundColor = .clear
                iv.contentMode = .scaleAspectFit
            } else if let go = googleImg, img.pngData() == go.pngData() {
                iv.backgroundColor = .white
                iv.layer.cornerRadius = 13
                iv.clipsToBounds = true
            }
        }

        // Mount Nexus Aquarium Light brand header in place of old ESP RainMaker banner
        let hostContainer = bannerAnchorView?.superview ?? topView ?? view!
        if hostContainer.viewWithTag(9902) == nil {
            let stack = UIStackView()
            stack.tag = 9902
            stack.axis = .vertical
            stack.alignment = .center
            stack.spacing = 4
            stack.translatesAutoresizingMaskIntoConstraints = false

            let logoWrap = UIView()
            logoWrap.backgroundColor = UIColor(hexString: "#0C1729")
            logoWrap.layer.cornerRadius = 15
            logoWrap.layer.borderWidth = 1.2
            logoWrap.layer.borderColor = UIColor(hexString: "#00F0FF").withAlphaComponent(0.32).cgColor
            logoWrap.layer.masksToBounds = true
            logoWrap.translatesAutoresizingMaskIntoConstraints = false
            NSLayoutConstraint.activate([
                logoWrap.widthAnchor.constraint(equalToConstant: 52),
                logoWrap.heightAnchor.constraint(equalToConstant: 52)
            ])

            let logoImg = UIImageView(image: UIImage(named: "brand_icon"))
            logoImg.tag = 9903
            logoImg.contentMode = .scaleAspectFill
            logoImg.translatesAutoresizingMaskIntoConstraints = false
            logoWrap.addSubview(logoImg)
            NSLayoutConstraint.activate([
                logoImg.topAnchor.constraint(equalTo: logoWrap.topAnchor),
                logoImg.bottomAnchor.constraint(equalTo: logoWrap.bottomAnchor),
                logoImg.leadingAnchor.constraint(equalTo: logoWrap.leadingAnchor),
                logoImg.trailingAnchor.constraint(equalTo: logoWrap.trailingAnchor)
            ])

            let title = UILabel()
            title.text = "Nexus Aquarium Light"
            title.font = UIFont.systemFont(ofSize: 20, weight: .bold)
            title.textColor = UIColor(hexString: "#F1F5F9")

            let sub = UILabel()
            sub.text = "SMART AQUARIUM LIGHT • WS2812B"
            sub.font = UIFont.systemFont(ofSize: 10, weight: .bold)
            sub.textColor = UIColor(hexString: "#00E5FF")

            stack.addArrangedSubview(logoWrap)
            stack.addArrangedSubview(title)
            stack.addArrangedSubview(sub)
            stack.setCustomSpacing(6, after: logoWrap)

            hostContainer.addSubview(stack)
            if let anchor = bannerAnchorView {
                NSLayoutConstraint.activate([
                    stack.centerXAnchor.constraint(equalTo: anchor.centerXAnchor),
                    stack.centerYAnchor.constraint(equalTo: anchor.centerYAnchor, constant: 4)
                ])
            } else {
                NSLayoutConstraint.activate([
                    stack.centerXAnchor.constraint(equalTo: hostContainer.centerXAnchor),
                    stack.topAnchor.constraint(equalTo: hostContainer.safeAreaLayoutGuide.topAnchor, constant: 12)
                ])
            }
        }

        // Style all auth text fields to match Android dark rounded inputs
        [username, password, email, registerPassword, confirmPassword].forEach { styleDarkTextField($0) }
    }

    private func addNexusConsentBranding() {
        guard let container = agreementView, container.viewWithTag(9901) == nil else { return }
        let stack = UIStackView()
        stack.tag = 9901
        stack.axis = .vertical
        stack.alignment = .center
        stack.spacing = 6
        stack.translatesAutoresizingMaskIntoConstraints = false

        let titleLabel = UILabel()
        titleLabel.text = "Nexus Aquarium Light"
        titleLabel.font = UIFont.systemFont(ofSize: 28, weight: .bold)
        titleLabel.textColor = UIColor(hexString: "#F1F5F9")

        let subLabel = UILabel()
        subLabel.text = "SMART AQUARIUM LIGHT • WS2812B"
        subLabel.font = UIFont.systemFont(ofSize: 11, weight: .bold)
        subLabel.textColor = UIColor(hexString: "#00E5FF")

        let badgeLabel = UILabel()
        badgeLabel.text = "  ● ESP32-C3 RainMaker Platform  "
        badgeLabel.font = UIFont.systemFont(ofSize: 11, weight: .bold)
        badgeLabel.textColor = UIColor(hexString: "#00E5FF")
        badgeLabel.backgroundColor = UIColor(hexString: "#103647")
        badgeLabel.layer.cornerRadius = 11
        badgeLabel.layer.masksToBounds = true
        badgeLabel.heightAnchor.constraint(equalToConstant: 24).isActive = true

        stack.addArrangedSubview(titleLabel)
        stack.addArrangedSubview(subLabel)
        stack.addArrangedSubview(badgeLabel)
        stack.setCustomSpacing(12, after: subLabel)

        container.addSubview(stack)
        NSLayoutConstraint.activate([
            stack.centerXAnchor.constraint(equalTo: container.centerXAnchor),
            stack.centerYAnchor.constraint(equalTo: container.centerYAnchor, constant: 100)
        ])
    }

    override func viewDidLayoutSubviews() {
        super.viewDidLayoutSubviews()
        applyPrimaryGradient(to: signInButton)
        applyPrimaryGradient(to: signUpButton)
    }

    override func prepare(for segue: UIStoryboardSegue, sender _: Any?) {
        if let signUpConfirmationViewController = segue.destination as? ConfirmSignUpViewController {
            signUpConfirmationViewController.sentTo = sentTo
        }
    }
    
    // UITextViewDelegate method to handle callbacks for clickable text.
    func textView(_ textView: UITextView, shouldInteractWith URL: URL, in characterRange: NSRange, interaction: UITextItemInteraction) -> Bool {
        if URL.absoluteString == privacyLink {
            openPrivacy(self)
            return false
        } else if URL.absoluteString == termsOfUseLink {
            openTC(self)
            return false
        }
        return true
    }
    
    @IBAction func segmentChange(sender _: UISegmentedControl) {
        changeSegment()
    }

    @IBAction func clickOnAgree(_: Any) {
        checked = !checked
        if checked {
            checkBox.setImage(UIImage(named: "checkbox_checked"), for: .normal)
        } else {
            checkBox.setImage(UIImage(named: "checkbox_unchecked"), for: .normal)
        }
    }

    func changeSegment() {
        if segmentControl.selectedSegmentIndex == 1 {
            UIView.animate(withDuration: 0.5) {
                self.signInView.isHidden = true
                self.signUpView.isHidden = false
            }
        } else {
            UIView.animate(withDuration: 0.5) {
                self.signInView.isHidden = false
                self.signUpView.isHidden = true
            }
        }
        segmentControl.changeUnderlinePosition()
    }

    @IBAction func loginWithGoogle(_: Any) {
        loginWith(idProvider: "Google")
    }

    @IBAction func loginWithApple(_: Any) {
        loginWith(idProvider: "SignInWithApple")
    }

    @IBAction func loginWithGithub(_: Any) {
        loginWith(idProvider: "GitHub")
    }

    func loginWith(idProvider: String) {
        let service = ESPIdProviderLoginService(presenter: self, presentationContextProvider: self)
        self.idProviderService = service
        service.loginWith(idProvider: idProvider)
    }

    func requestToken(code: String) {
        let url = Configuration.shared.awsConfiguration.authURL + "/token"
        let parameters = ["grant_type": "authorization_code", "client_id": Configuration.shared.awsConfiguration.appClientId!, "code": code, "redirect_uri": Configuration.shared.awsConfiguration.redirectURL]
        let headers: HTTPHeaders = ["Content-Type": "application/x-www-form-urlencoded"]
        NetworkManager.shared.genericRequest(url: url, method: .post, parameters: parameters, encoding: URLEncoding.default,
                                             headers: headers) { response in
            if let json = response {
                if let idToken = json["id_token"] as? String, let refreshToken = json["refresh_token"] as? String, let accessToken = json["access_token"] as? String {
                    User.shared.updateUserInfo(token: idToken, provider: .other)
                    User.shared.updateDeviceList = true
                    let refreshTokenInfo = ["token": refreshToken, "time": Date(), "expire_in": json["expires_in"] as? Int ?? 3600] as [String: Any]
                    User.shared.accessToken = accessToken
                    UserDefaults.standard.set(refreshTokenInfo, forKey: Constants.refreshTokenKey)
                    UserDefaults.standard.set(accessToken, forKey: Constants.accessTokenKey)
                    DispatchQueue.main.async {
                        // Configure remote notification.
                        self.appDelegate?.configureRemoteNotifications()
                        self.dismiss(animated: true, completion: nil)
                    }
                }
            }
        }
    }

    func getViewController() -> UIViewController {
        return self
    }

    @IBAction func signInPressed(_: AnyObject) {
        dismissKeyboard()
        signInButton.isEnabled = false
        if ESPNetworkMonitor.shared.isConnectedToNetwork {
            guard let usernameValue = username.text, !usernameValue.isEmpty, let password = password.text, !password.isEmpty else {
                let alertController = UIAlertController(title: "Missing information",
                                                        message: "Please enter a valid user name and password",
                                                        preferredStyle: .alert)
                let retryAction = UIAlertAction(title: "Retry", style: .default, handler: nil)
                alertController.addAction(retryAction)
                present(alertController, animated: true, completion: nil)
                signInButton.isEnabled = true
                return
            }
            signIn(username: usernameValue, password: password)
        }
    }

    func signIn(username: String, password: String) {
        Utility.showLoader(message: "Signing in", view: view)
        User.shared.username = username
        let service = ESPLoginService(presenter: self)
        self.loginService = service
        service.loginUser(name: username, password: password)
    }

    func showAlert() {
        let alertController = UIAlertController(title: "Failure",
                                                message: "Failed to login. Please try again.",
                                                preferredStyle: .alert)
        let retryAction = UIAlertAction(title: "Retry", style: .default, handler: nil)
        alertController.addAction(retryAction)
        present(alertController, animated: true, completion: nil)
    }

    @IBAction func signUp(_ sender: AnyObject) {
        dismissKeyboard()
        if ESPNetworkMonitor.shared.isConnectedToNetwork {
            guard let userNameValue = email.text, !userNameValue.isEmpty,
                  let passwordValue = registerPassword.text, !passwordValue.isEmpty
            else {
                let alertController = UIAlertController(title: "Missing Required Fields",
                                                        message: "Username / Password are required for registration.",
                                                        preferredStyle: .alert)
                let okAction = UIAlertAction(title: "Ok", style: .default, handler: nil)
                alertController.addAction(okAction)
                present(alertController, animated: true, completion: nil)
                return
            }

            if let confirmPasswordValue = confirmPassword.text, confirmPasswordValue != passwordValue {
                let alertController = UIAlertController(title: "Mismatch",
                                                        message: "Re-entered password do not match.",
                                                        preferredStyle: .alert)
                let okAction = UIAlertAction(title: "Ok", style: .default, handler: nil)
                alertController.addAction(okAction)
                present(alertController, animated: true, completion: nil)
                return
            }

            if !checked {
                let alertController = UIAlertController(title: "Error!!",
                                                        message: "Please accept our terms and condition before signing up",
                                                        preferredStyle: .alert)
                let okAction = UIAlertAction(title: "Ok", style: .default, handler: nil)
                alertController.addAction(okAction)
                present(alertController, animated: true, completion: nil)
                return
            }
            signUpButton.isEnabled = false
            Utility.showLoader(message: "", view: view)

            // sign up the user
            let service = ESPCreateUserService(presenter: self)
            service.createNewUser(name: userNameValue, password: passwordValue)
        }
    }

    @objc func keyboardNotification(notification _: NSNotification) {}

    @objc func dismissKeyboard() {
        // Causes the view (or one of its embedded text fields) to resign the first responder status.
        view.endEditing(true)
    }

    @objc func keyboardWillShow(notification _: NSNotification) {
        if signUpView.isHidden {
            UIView.animate(withDuration: 0.45, animations: {
                self.signInTopSpace.constant = -100.0
            })
        } else {
            UIView.animate(withDuration: 0.45, animations: {
                self.signUpTopView.constant = -50.0
            })
        }
    }

    @objc func keyboardWillHide(notification _: NSNotification) {
        if signUpView.isHidden {
            UIView.animate(withDuration: 0.45, animations: {
                self.signInTopSpace.constant = 0
            })
        } else {
            UIView.animate(withDuration: 0.45, animations: {
                self.signUpTopView.constant = 0
            })
        }
    }

    @IBAction func openPrivacy(_: Any) {
        showDocumentVC(url: Configuration.shared.externalLinks.privacyPolicyURL)
    }

    @IBAction func openDocumentation(_: Any) {
        showDocumentVC(url: Configuration.shared.externalLinks.documentationURL)
    }

    @IBAction func openTC(_: Any) {
        showDocumentVC(url: Configuration.shared.externalLinks.termsOfUseURL)
    }

    func showDocumentVC(url: String) {
        let storyboard = UIStoryboard(name: "Login", bundle: nil)
        let documentVC = storyboard.instantiateViewController(withIdentifier: "documentVC") as! DocumentViewController
        modalPresentationStyle = .popover
        documentVC.documentLink = url
        present(documentVC, animated: true, completion: nil)
    }
    
    func getUserInfo(token: String, provider: ServiceProvider) {
        do {
            let json = try decode(jwt: token)
            User.shared.userInfo.username = json.body["cognito:username"] as? String ?? ""
            User.shared.userInfo.email = json.body["email"] as? String ?? ""
            User.shared.userInfo.userID = json.body["custom:user_id"] as? String ?? ""
            User.shared.userInfo.loggedInWith = provider
            User.shared.userInfo.saveUserInfo()
        } catch {
            print("error parsing token")
        }
        User.shared.updateDeviceList = true
    }

    func goToConfirmUserScreen() {
        let storyboard = UIStoryboard(name: "Login", bundle: nil)
        let confirmUserVC = storyboard.instantiateViewController(withIdentifier: "confirmSignUpVC") as! ConfirmSignUpViewController
        confirmUserVC.confirmExistingUser = true
        confirmUserVC.sentTo = username.text ?? ""
        navigationController?.pushViewController(confirmUserVC, animated: true)
    }

    func resendConfirmationCode() {
        
        let service = ESPCreateUserService(presenter: self)
        service.createNewUser(name: username.text ?? "", password: password.text ?? "")
    }
    
    // MARK: Landing View
    
    @IBAction func agreementBoxClicked(_ sender: Any) {
        agreementChecked = !agreementChecked
        if agreementChecked {
            agreementBox.setImage(UIImage(named: "checkbox_checked"), for: .normal)
        } else {
            agreementBox.setImage(UIImage(named: "checkbox_unchecked"), for: .normal)
        }
    }
    
    @IBAction func proceedClicked(_ sender: Any) {
        if !agreementChecked {
            let alertController = UIAlertController(title: "Error!!",
                                                    message: "Please accept our terms and condition before signing up",
                                                    preferredStyle: .alert)
            let okAction = UIAlertAction(title: "Ok", style: .default, handler: nil)
            alertController.addAction(okAction)
            present(alertController, animated: true, completion: nil)
            return
        } else {
            UIView.transition(with: agreementView, duration: 1.0, options: .transitionFlipFromRight) {
                self.agreementView.isHidden = true
            }
        }
    }
}

extension SignInViewController: UIAdaptivePresentationControllerDelegate {
    func adaptivePresentationStyle(for _: UIPresentationController) -> UIModalPresentationStyle {
        return UIModalPresentationStyle.fullScreen
    }
}

extension SignInViewController: ASWebAuthenticationPresentationContextProviding {
    @available(iOS 12.0, *)

    func presentationAnchor(for _: ASWebAuthenticationSession) -> ASPresentationAnchor {
        return view.window ?? ASPresentationAnchor()
    }
}

extension SignInViewController: UITextFieldDelegate {
    func textFieldShouldReturn(_ textField: UITextField) -> Bool {
        switch textField {
        case username:
            password.becomeFirstResponder()
        case password:
            password.resignFirstResponder()
            signInPressed(textField)
        case email:
            registerPassword.becomeFirstResponder()
        case registerPassword:
            confirmPassword.becomeFirstResponder()
        case confirmPassword:
            confirmPassword.resignFirstResponder()
        default:
            return true
        }
        return true
    }
}

extension SignInViewController: ESPLoginPresentationLogic {
    func loginCompleted(withError error: ESPAPIError?) {
        DispatchQueue.main.async {
            Utility.hideLoader(view: self.view)
            self.signInButton.isEnabled = true
            if error != nil {
                var title: String? = "Error"
                var message: String? = ""
                switch error {
                case .serverError(let serverError):
                    if (serverError as NSError).code == 33 {
                        self.resendConfirmationCode()
                        return
                    }
                    if let text = (serverError as NSError).userInfo["__type"] as? String {
                        title = text
                    }
                    if let text = (serverError as NSError).userInfo["message"] as? String {
                        message = text
                    } else {
                        message = serverError.localizedDescription
                    }
                case .errorCode(let errorCode, let desc):
                    if errorCode == ESPErrorCodeDescription.emailNotVerifiedKey {
                        self.resendConfirmationCode()
                        return
                    }
                    message = desc
                default:
                    message = error?.localizedDescription ?? "Đăng nhập thất bại. Vui lòng kiểm tra lại email/mật khẩu hoặc kết nối mạng."
                }
                let alertController = UIAlertController(title: title,
                                                        message: message,
                                                        preferredStyle: .alert)
                let retryAction = UIAlertAction(title: "Retry",
                                                style: .default,
                                                handler: nil)
                alertController.addAction(retryAction)
                self.present(alertController, animated: true, completion: nil)
            } else {
                self.username.text = nil
                self.password.text = nil
                User.shared.updateUserInfo = true
                // Configure remote notification.
                self.appDelegate?.configureRemoteNotifications()
                self.dismiss(animated: true, completion: nil)
            }
        }
    }
}

extension SignInViewController: ESPCreateUserPresentationLogic {
    
    func verifyUser(withName name: String, andPassword password: String, withError error: ESPAPIError?) {
        DispatchQueue.main.async {
            Utility.hideLoader(view: self.view)
            self.signUpButton.isEnabled = true
            if error != nil {
                self.handleError(error: error, buttonTitle: "Retry")
            } else {
                User.shared.username = name
                User.shared.password = password
                self.sentTo = name
                self.performSegue(withIdentifier: "confirmSignUpSegue", sender: self.signUpButton)
            }
        }
    }
    
    func userVerified(withError error: ESPAPIError?) {}
}

extension SignInViewController: ESPIdProviderLoginPresenter {
    
    func loginFailed() {
        DispatchQueue.main.async {
            self.showAlert()
        }
    }
    
    func loginSuccess(requestToken: RequestToken) {
        let umTokenWorker = ESPTokenWorker.shared
        if let refreshToken = requestToken.refreshToken {
            umTokenWorker.save(value: refreshToken, key: Constants.refreshTokenKey)
        }
        if let idToken = requestToken.idToken {
            umTokenWorker.save(value: idToken, key: Constants.idTokenKey)
            self.getUserInfo(token: idToken, provider: .other)
        }
        if let accessToken = requestToken.accessToken {
            User.shared.accessToken = accessToken
            umTokenWorker.save(value: accessToken, key: Constants.accessTokenKey)
            DispatchQueue.main.async {
                // Configure remote notification.
                self.appDelegate?.configureRemoteNotifications()
                self.dismiss(animated: true, completion: nil)
            }
        }
    }
}
